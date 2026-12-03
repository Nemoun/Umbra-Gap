#include "LightProbePass.hpp"

#include "../scene/SceneSnapshot.hpp"

#include <GL/glew.h>

#include <algorithm>
#include <stdexcept>

namespace umbra {
namespace {
constexpr int pointCount = 3;
constexpr auto bufferSize = maxProbeGroups * pointCount * sizeof(float);
}

LightProbePass::LightProbePass(const std::filesystem::path& assetRoot)
    : shader_(assetRoot / "shaders/shadow/debug.vert", assetRoot / "shaders/probe/light.frag",
              assetRoot / "shaders/common/lighting.glsl"),
      lightUniforms_(shader_, false, maxExposureLights), pointsLocation_(shader_.uniformLocation("uProbePositions[0]")) {
    glGenTextures(1, &colorTexture_);
    glBindTexture(GL_TEXTURE_2D, colorTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, pointCount, maxProbeGroups, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenFramebuffers(1, &framebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture_, 0);
    const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &framebuffer_);
        glDeleteTextures(1, &colorTexture_);
        throw std::runtime_error("Light probe framebuffer is incomplete");
    }

    for (Slot& slot : slots_) {
        glGenBuffers(1, &slot.buffer);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER, bufferSize, nullptr, GL_STREAM_READ);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
}

LightProbePass::~LightProbePass() {
    for (const Slot& slot : slots_) {
        if (slot.fence) {
            glDeleteSync(slot.fence);
        }
        glDeleteBuffers(1, &slot.buffer);
    }
    glDeleteFramebuffers(1, &framebuffer_);
    glDeleteTextures(1, &colorTexture_);
}

bool LightProbePass::submit(const SceneSnapshot& scene, const ShadowMatrices& matrices,
                            const Transform* players, int count) {
    const auto available = std::find_if(slots_.begin(), slots_.end(), [](const Slot& slot) {
        return !slot.fence;
    });
    if (available == slots_.end()) {
        return false;
    }

    constexpr int lightStride = maxProbeGroups * pointCount * 3;
    std::array<float, maxExposureLights * lightStride> positions{};
    for (int light = 0; light < maxExposureLights; ++light) {
        if (!scene.lights[light].enabled) continue;
        int i = light * lightStride;
        for (int row = 0; row < count; ++row) {
            for (Vec3 point : lightProbePoints(players[row], scene.lights[light])) {
                positions[i++] = point.x;
                positions[i++] = point.y;
                positions[i++] = point.z;
            }
        }
    }

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glViewport(0, 0, pointCount, count);
    glDisable(GL_DEPTH_TEST);
    shader_.bind();
    lightUniforms_.upload(scene.lights, matrices);
    glUniform3fv(pointsLocation_, maxExposureLights * maxProbeGroups * pointCount, positions.data());
    glDrawArrays(GL_TRIANGLES, 0, 3);

    Slot& slot = *available;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
    glReadPixels(0, 0, pointCount, count, GL_RED, GL_FLOAT, nullptr);
    slot.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    slot.frame = scene.frame;
    slot.generation = scene.generation;
    slot.count = count;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!slot.fence) {
        throw std::runtime_error("Cannot create light probe readback fence");
    }
    return true;
}

std::optional<LightProbeResult> LightProbePass::poll(std::uint64_t generation, std::uint64_t frame) {
    std::optional<LightProbeResult> latest;
    for (Slot& slot : slots_) {
        if (!slot.fence || slot.frame >= frame) {
            continue;
        }
        const auto status = glClientWaitSync(slot.fence, 0, 0);
        if (status == GL_TIMEOUT_EXPIRED) {
            continue;
        }
        if (status == GL_WAIT_FAILED) {
            throw std::runtime_error("Cannot poll light probe readback fence");
        }
        glDeleteSync(slot.fence);
        slot.fence = nullptr;
        if (slot.generation != generation || (latest && slot.frame <= latest->frame)) {
            continue;
        }

        glBindBuffer(GL_PIXEL_PACK_BUFFER, slot.buffer);
        const auto* data = static_cast<const float*>(glMapBufferRange(
            GL_PIXEL_PACK_BUFFER, 0, slot.count * pointCount * sizeof(float), GL_MAP_READ_BIT));
        if (!data) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            throw std::runtime_error("Cannot map completed light probe readback");
        }
        LightProbeResult result{slot.frame, slot.generation, frame - slot.frame, slot.count, {}};
        for (int row = 0; row < slot.count; ++row) {
            std::copy_n(data + row * pointCount, pointCount, result.exposures[row].points.begin());
        }
        const bool valid = glUnmapBuffer(GL_PIXEL_PACK_BUFFER) == GL_TRUE;
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        if (!valid) {
            throw std::runtime_error("Light probe readback buffer contents were invalidated");
        }
        latest = result;
    }
    return latest;
}
}

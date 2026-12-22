#include "PostProcess.hpp"

#include "../app/ThirdPersonCamera.hpp"

#include <GL/glew.h>

#include <initializer_list>
#include <stdexcept>
#include <string>

namespace umbra {
namespace {
void bindTexture(GLenum unit, GLuint texture) {
    glActiveTexture(unit);
    glBindTexture(GL_TEXTURE_2D, texture);
}

void setSamplers(const ShaderProgram& shader, std::initializer_list<const char*> names) {
    shader.bind();
    int unit = 0;
    for (const char* name : names) {
        glUniform1i(shader.uniformLocation(name), unit++);
    }
}

void allocateTexture(GLuint texture, GLint internalFormat, GLenum format, int width, int height, GLint filter) {
    bindTexture(GL_TEXTURE0, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void checkFramebuffer(const char* name) {
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        throw std::runtime_error(std::string("Incomplete framebuffer: ") + name);
    }
}

int reducedSize(int dimension, int divisor) {
    return (dimension + divisor - 1) / divisor;
}

void fullscreen() {
    glDrawArrays(GL_TRIANGLES, 0, 3);
}
}

PostProcess::PostProcess(const std::filesystem::path& assets)
    : occlusion_(assets / "shaders/shadow/debug.vert", assets / "shaders/post/occlusion.frag",
                 assets / "shaders/post/depth.glsl"),
      occlusionBlur_(assets / "shaders/shadow/debug.vert", assets / "shaders/post/occlusion_blur.frag",
                     assets / "shaders/post/depth.glsl"),
      combine_(assets / "shaders/shadow/debug.vert", assets / "shaders/post/combine.frag",
               assets / "shaders/post/depth.glsl"),
      outline_(assets / "shaders/shadow/debug.vert", assets / "shaders/post/outline.frag",
               assets / "shaders/post/depth.glsl"),
      bloomExtract_(assets / "shaders/shadow/debug.vert", assets / "shaders/post/bloom_extract.frag"),
      bloomBlur_(assets / "shaders/shadow/debug.vert", assets / "shaders/post/bloom_blur.frag"),
      present_(assets / "shaders/shadow/debug.vert", assets / "shaders/post/present.frag"),
      occlusionProjection_(occlusion_.uniformLocation("uProjectionScale")),
      occlusionBasis_(occlusion_.uniformLocation("uWorldToView")),
      occlusionRange_(occlusion_.uniformLocation("uDepthRange")),
      contactProfile_(occlusion_.uniformLocation("uContactProfile")),
      blurOcclusionRange_(occlusionBlur_.uniformLocation("uDepthRange")),
      blurOcclusionStep_(occlusionBlur_.uniformLocation("uStep")),
      combineRange_(combine_.uniformLocation("uDepthRange")),
      combineEnabled_(combine_.uniformLocation("uUseOcclusion")),
      skyEnabled_(combine_.uniformLocation("uNightSky")),
      skyBasis_(combine_.uniformLocation("uSkyBasis")),
      moonDirection_(combine_.uniformLocation("uMoonDirection")),
      regionalSky_(combine_.uniformLocation("uRegionalSky")),
      skyColors_(combine_.uniformLocation("uSkyColors[0]")),
      fog_(combine_.uniformLocation("uFog")),
      outlineRange_(outline_.uniformLocation("uDepthRange")),
      bloomStep_(bloomBlur_.uniformLocation("uStep")),
      presentBloom_(present_.uniformLocation("uUseBloom")),
      presentToneMap_(present_.uniformLocation("uToneMap")),
      presentGrade_(present_.uniformLocation("uGrade")),
      presentBalance_(present_.uniformLocation("uBalance")),
      presentDanger_(present_.uniformLocation("uDanger")) {
    setSamplers(occlusion_, {"uDepth", "uNormal"});
    setSamplers(occlusionBlur_, {"uSource", "uDepth", "uNormal"});
    setSamplers(combine_, {"uDirect", "uAmbient", "uOcclusion", "uDepth", "uNormal"});
    setSamplers(outline_, {"uDepth", "uNormal"});
    setSamplers(bloomExtract_, {"uSource"});
    setSamplers(bloomBlur_, {"uSource"});
    setSamplers(present_, {"uScene", "uBloom"});
    glGenFramebuffers(1, &sceneFramebuffer_);
    glGenFramebuffers(1, &compositeFramebuffer_);
    glGenTextures(static_cast<GLsizei>(sceneColors_.size()), sceneColors_.data());
    glGenTextures(1, &depth_);
    glGenTextures(1, &compositeColor_);
    for (auto* pair : {&occlusionTargets_, &bloomTargets_}) {
        for (auto& target : *pair) {
            glGenFramebuffers(1, &target.framebuffer);
            glGenTextures(1, &target.texture);
        }
    }
}

PostProcess::~PostProcess() {
    for (auto* pair : {&occlusionTargets_, &bloomTargets_}) {
        for (auto& target : *pair) {
            glDeleteFramebuffers(1, &target.framebuffer);
            glDeleteTextures(1, &target.texture);
        }
    }
    glDeleteFramebuffers(1, &sceneFramebuffer_);
    glDeleteFramebuffers(1, &compositeFramebuffer_);
    glDeleteTextures(static_cast<GLsizei>(sceneColors_.size()), sceneColors_.data());
    glDeleteTextures(1, &depth_);
    glDeleteTextures(1, &compositeColor_);
}

void PostProcess::resize(int width, int height) {
    width_ = width;
    height_ = height;
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer_);
    constexpr GLenum buffers[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
    for (std::size_t i = 0; i < sceneColors_.size(); ++i) {
        allocateTexture(sceneColors_[i], GL_RGBA16F, GL_RGBA, width, height, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, buffers[i], GL_TEXTURE_2D, sceneColors_[i], 0);
    }
    allocateTexture(depth_, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, width, height, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_, 0);
    glDrawBuffers(3, buffers);
    checkFramebuffer("opaque HDR scene");

    glBindFramebuffer(GL_FRAMEBUFFER, compositeFramebuffer_);
    allocateTexture(compositeColor_, GL_RGBA16F, GL_RGBA, width, height, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, compositeColor_, 0);
    checkFramebuffer("HDR composite");

    for (const auto& target : occlusionTargets_) {
        glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
        allocateTexture(target.texture, GL_R16F, GL_RED, reducedSize(width, 2), reducedSize(height, 2), GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
        checkFramebuffer("ambient occlusion");
    }
    for (const auto& target : bloomTargets_) {
        glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
        allocateTexture(target.texture, GL_RGBA16F, GL_RGBA, reducedSize(width, 4), reducedSize(height, 4), GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
        checkFramebuffer("bloom");
    }
    bindTexture(GL_TEXTURE0, 0);
}

void PostProcess::beginScene(int width, int height, Vec3 background) {
    if (width != width_ || height != height_) resize(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer_);
    const float color[] = {background.x, background.y, background.z, 1.0f};
    constexpr float zero[] = {0.0f, 0.0f, 0.0f, 0.0f};
    constexpr float farDepth = 1.0f;
    glClearBufferfv(GL_COLOR, 0, color);
    glClearBufferfv(GL_COLOR, 1, zero);
    glClearBufferfv(GL_COLOR, 2, zero);
    glClearBufferfv(GL_DEPTH, 0, &farDepth);
}

void PostProcess::composite(const CameraView& view, float focal, float nearPlane, float farPlane, bool occlusion,
                            bool nightSky, Vec3 moonDirection, const std::optional<RegionLook>& look) {
    glDisable(GL_DEPTH_TEST);
    if (occlusion) {
        occlusionTimer_.begin();
        const int halfWidth = reducedSize(width_, 2);
        const int halfHeight = reducedSize(height_, 2);
        glViewport(0, 0, halfWidth, halfHeight);
        glBindFramebuffer(GL_FRAMEBUFFER, occlusionTargets_[0].framebuffer);
        occlusion_.bind();
        bindTexture(GL_TEXTURE0, depth_);
        bindTexture(GL_TEXTURE1, sceneColors_[2]);
        glUniform2f(occlusionProjection_, focal * height_ / width_, focal);
        const float basis[] = {view.right.x, view.up.x, view.forward.x,
                               view.right.y, view.up.y, view.forward.y,
                               view.right.z, view.up.z, view.forward.z};
        glUniformMatrix3fv(occlusionBasis_, 1, GL_FALSE, basis);
        glUniform2f(occlusionRange_, nearPlane, farPlane);
        glUniform1i(contactProfile_, look.has_value());
        fullscreen();

        occlusionBlur_.bind();
        bindTexture(GL_TEXTURE1, depth_);
        bindTexture(GL_TEXTURE2, sceneColors_[2]);
        glUniform2f(blurOcclusionRange_, nearPlane, farPlane);
        glBindFramebuffer(GL_FRAMEBUFFER, occlusionTargets_[1].framebuffer);
        bindTexture(GL_TEXTURE0, occlusionTargets_[0].texture);
        glUniform2f(blurOcclusionStep_, 1.0f / halfWidth, 0.0f);
        fullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, occlusionTargets_[0].framebuffer);
        bindTexture(GL_TEXTURE0, occlusionTargets_[1].texture);
        glUniform2f(blurOcclusionStep_, 0.0f, 1.0f / halfHeight);
        fullscreen();
        occlusionTimer_.end();
    }

    glBindFramebuffer(GL_FRAMEBUFFER, compositeFramebuffer_);
    // The fullscreen shaders sample scene depth. Attach it for depth testing only after they finish.
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
    glViewport(0, 0, width_, height_);
    combine_.bind();
    bindTexture(GL_TEXTURE0, sceneColors_[0]);
    bindTexture(GL_TEXTURE1, sceneColors_[1]);
    bindTexture(GL_TEXTURE2, occlusionTargets_[0].texture);
    bindTexture(GL_TEXTURE3, depth_);
    bindTexture(GL_TEXTURE4, sceneColors_[2]);
    glUniform2f(combineRange_, nearPlane, farPlane);
    glUniform1i(combineEnabled_, occlusion);
    glUniform1i(skyEnabled_, nightSky);
    glUniform1i(regionalSky_, look.has_value());
    if (look) {
        const float colors[] = {look->zenith.x, look->zenith.y, look->zenith.z,
            look->horizon.x, look->horizon.y, look->horizon.z, look->ground.x, look->ground.y, look->ground.z};
        glUniform3fv(skyColors_, 3, colors);
        glUniform4f(fog_, look->fog.x, look->fog.y, look->fog.z, look->fogDensity);
    }
    const float horizontal = static_cast<float>(width_) / (height_ * focal);
    const float skyBasis[] = {view.right.x * horizontal, view.right.y * horizontal, view.right.z * horizontal,
                              view.up.x / focal, view.up.y / focal, view.up.z / focal,
                              view.forward.x, view.forward.y, view.forward.z};
    glUniformMatrix3fv(skyBasis_, 1, GL_FALSE, skyBasis);
    glUniform3f(moonDirection_, -moonDirection.x, -moonDirection.y, -moonDirection.z);
    fullscreen();
    glActiveTexture(GL_TEXTURE0);
}

PostProcess::PassTimer::PassTimer() {
    glGenQueries(static_cast<GLsizei>(queries.size()), queries.data());
}

PostProcess::PassTimer::~PassTimer() {
    glDeleteQueries(static_cast<GLsizei>(queries.size()), queries.data());
}

std::optional<double> PostProcess::PassTimer::poll() {
    while (pending > 0) {
        const auto timer = queries[oldest];
        GLint ready = GL_FALSE;
        glGetQueryObjectiv(timer, GL_QUERY_RESULT_AVAILABLE, &ready);
        if (!ready) break;
        GLuint64 nanos = 0;
        glGetQueryObjectui64v(timer, GL_QUERY_RESULT, &nanos);
        milliseconds = static_cast<double>(nanos) / 1000000.0;
        oldest = (oldest + 1) % queries.size();
        --pending;
    }
    return milliseconds;
}

// If all three queries are still in flight, skip timing rather than stall the GPU.
void PostProcess::PassTimer::begin() {
    poll();
    if (pending < queries.size()) glBeginQuery(GL_TIME_ELAPSED, queries[(oldest + pending) % queries.size()]);
}

void PostProcess::PassTimer::end() {
    if (pending == queries.size()) return;
    glEndQuery(GL_TIME_ELAPSED);
    ++pending;
}

void PostProcess::outline(float nearPlane, float farPlane) {
    outlineTimer_.begin();
    outline_.bind();
    bindTexture(GL_TEXTURE0, depth_);
    bindTexture(GL_TEXTURE1, sceneColors_[2]);
    glUniform2f(outlineRange_, nearPlane, farPlane);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    fullscreen();
    glDisable(GL_BLEND);
    outlineTimer_.end();
    glActiveTexture(GL_TEXTURE0);
}

void PostProcess::beginTransparency() const {
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_, 0);
    glEnable(GL_DEPTH_TEST);
}

void PostProcess::present(const PostEffects& effects, const std::optional<RegionLook>& look, Vec3 danger, bool grading) const {
    glDisable(GL_DEPTH_TEST);
    if (effects.bloom) {
        const int quarterWidth = reducedSize(width_, 4);
        const int quarterHeight = reducedSize(height_, 4);
        glViewport(0, 0, quarterWidth, quarterHeight);
        glBindFramebuffer(GL_FRAMEBUFFER, bloomTargets_[0].framebuffer);
        bloomExtract_.bind();
        bindTexture(GL_TEXTURE0, compositeColor_);
        fullscreen();

        bloomBlur_.bind();
        glBindFramebuffer(GL_FRAMEBUFFER, bloomTargets_[1].framebuffer);
        bindTexture(GL_TEXTURE0, bloomTargets_[0].texture);
        glUniform2f(bloomStep_, 1.0f / quarterWidth, 0.0f);
        fullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, bloomTargets_[0].framebuffer);
        bindTexture(GL_TEXTURE0, bloomTargets_[1].texture);
        glUniform2f(bloomStep_, 0.0f, 1.0f / quarterHeight);
        fullscreen();
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width_, height_);
    present_.bind();
    bindTexture(GL_TEXTURE0, compositeColor_);
    bindTexture(GL_TEXTURE1, bloomTargets_[0].texture);
    glUniform3f(presentDanger_, danger.x/width_, danger.y/height_, danger.z);
    glUniform1i(presentBloom_, effects.bloom);
    glUniform1i(presentToneMap_, effects.toneMapping);
    if (grading && look)
        glUniform4f(presentBalance_,look->balance.x-.5f,look->balance.y-.5f,
                    look->balance.z-.5f,look->contrast);
    else glUniform4f(presentBalance_,0,0,0,0);
    if (look) glUniform3f(presentGrade_, look->exposure, look->saturation, look->bloom);
    else glUniform3f(presentGrade_, 1, 1, 0.16f);
    fullscreen();
    // Later passes and the next frame bind their inputs explicitly.
    for (int unit = 4; unit >= 0; --unit) bindTexture(GL_TEXTURE0 + unit, 0);
}
}

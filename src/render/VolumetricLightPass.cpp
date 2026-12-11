#include "VolumetricLightPass.hpp"

#include "../app/ThirdPersonCamera.hpp"

#include <GL/glew.h>

namespace umbra {
VolumetricLightPass::VolumetricLightPass(const std::filesystem::path& assetRoot)
    : shader_(assetRoot / "shaders/shadow/debug.vert", assetRoot / "shaders/post/beam.frag",
              assetRoot / "shaders/common/lighting.glsl"),
      uniforms_(shader_, true),
      eye_(shader_.uniformLocation("uEye")),
      forward_(shader_.uniformLocation("uForward")),
      rayRight_(shader_.uniformLocation("uRayRight")),
      rayUp_(shader_.uniformLocation("uRayUp")),
      depthRange_(shader_.uniformLocation("uDepthRange")),
      scatteringScale_(shader_.uniformLocation("uScatteringScale")),
      tightBeam_(shader_.uniformLocation("uTightBeam")) {
    shader_.bind();
    glUniform1i(shader_.uniformLocation("uSceneDepth"), 1);
    glGenTextures(1, &depthTexture_);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

VolumetricLightPass::~VolumetricLightPass() {
    glDeleteTextures(1, &depthTexture_);
}

void VolumetricLightPass::draw(int width, int height, const CameraView& view, const SceneLights& lights,
                               const ShadowMatrices& matrices, float focal, float nearPlane, float farPlane,
                               unsigned int sceneDepth, float scatteringScale, bool tightBeam) {
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, sceneDepth ? sceneDepth : depthTexture_);
    if (!sceneDepth) {
        // The direct-to-window path needs a copy. The HDR path already owns a depth texture.
        if (width_ != width || height_ != height) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height,
                         0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
            width_ = width;
            height_ = height;
        }
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
    }

    shader_.bind();
    uniforms_.upload(lights, matrices);
    const float horizontal = static_cast<float>(width) / (height * focal);
    glUniform3f(eye_, view.eye.x, view.eye.y, view.eye.z);
    glUniform3f(forward_, view.forward.x, view.forward.y, view.forward.z);
    glUniform3f(rayRight_, view.right.x * horizontal, view.right.y * horizontal, view.right.z * horizontal);
    glUniform3f(rayUp_, view.up.x / focal, view.up.y / focal, view.up.z / focal);
    glUniform2f(depthRange_, nearPlane, farPlane);
    glUniform1f(scatteringScale_, scatteringScale);
    glUniform1i(tightBeam_, tightBeam);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
}
}

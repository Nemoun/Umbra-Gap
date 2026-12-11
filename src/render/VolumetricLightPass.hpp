#pragma once

#include "LightUniforms.hpp"
#include "ShaderProgram.hpp"

namespace umbra {
struct CameraView;

class VolumetricLightPass {
public:
    explicit VolumetricLightPass(const std::filesystem::path& assetRoot);
    ~VolumetricLightPass();
    VolumetricLightPass(const VolumetricLightPass&) = delete;
    VolumetricLightPass& operator=(const VolumetricLightPass&) = delete;

    void draw(int width, int height, const CameraView& view, const SceneLights& lights,
              const ShadowMatrices& matrices, float focal, float nearPlane, float farPlane,
              unsigned int sceneDepth = 0, float scatteringScale = 1.0f, bool tightBeam = false);

private:
    ShaderProgram shader_;
    LightUniforms uniforms_;
    int eye_;
    int forward_;
    int rayRight_;
    int rayUp_;
    int depthRange_;
    int scatteringScale_;
    int tightBeam_;
    unsigned int depthTexture_ = 0;
    int width_ = 0;
    int height_ = 0;
};
}

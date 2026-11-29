#pragma once

#include "ShaderProgram.hpp"
#include "ShadowPass.hpp"
#include "../math/Vec3.hpp"

namespace umbra {
struct CameraView;
struct SceneSnapshot;
struct Transform;

class Renderer {
public:
    explicit Renderer(const std::filesystem::path& assetRoot);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void beginFrame(int width, int height, const CameraView& view) const;
    void drawBox(Vec3 center, Vec3 halfSize, float yaw = 0.0f, float brightness = 1.0f) const;
    void drawScene(const SceneSnapshot& scene) const;
    void drawLitScene(int width, int height, const CameraView& view, const SceneSnapshot& scene,
                      const Transform& player, bool showDepth) const;
    void verifyDepth(int width, int height) const;
    void verifyPlayerCentered(int width, int height) const;
    void verifySquareProjection(int width, int height) const;
    void verifyCratePixels(int occupiedX, int vacantX, int y, float brightness) const;

private:
    struct BoxUniforms {
        explicit BoxUniforms(const ShaderProgram& program);
        int center;
        int halfSize;
        int rotation;
    };
    void drawGeometry(const Transform& transform, const BoxUniforms& uniforms) const;

    ShaderProgram shader_;
    ShaderProgram depthShader_;
    ShaderProgram debugShader_;
    ShadowPass shadowPass_;
    BoxUniforms boxUniforms_;
    BoxUniforms depthBoxUniforms_;
    int viewProjectionLocation_;
    int depthViewProjectionLocation_;
    int brightnessLocation_;
    int useLightingLocation_;
    int lightViewProjectionLocation_;
    int lightPositionLocation_;
    int lightDirectionLocation_;
    int coneCosinesLocation_;
    int lightRangeLocation_;
    int lightIntensityLocation_;
    int debugDepthRangeLocation_;
    unsigned int vertexArray_ = 0;
    unsigned int vertexBuffer_ = 0;
    unsigned int indexBuffer_ = 0;
};
}

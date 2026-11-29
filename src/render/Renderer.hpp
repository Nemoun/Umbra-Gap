#pragma once

#include "ShaderProgram.hpp"
#include "../math/Vec3.hpp"

namespace umbra {
struct CameraView;
struct SceneSnapshot;

class Renderer {
public:
    explicit Renderer(const std::filesystem::path& assetRoot);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void beginFrame(int width, int height, const CameraView& view) const;
    void drawBox(Vec3 center, Vec3 halfSize, float yaw = 0.0f, float brightness = 1.0f) const;
    void drawScene(const SceneSnapshot& scene) const;
    void verifyDepth(int width, int height) const;
    void verifyPlayerCentered(int width, int height) const;
    void verifySquareProjection(int width, int height) const;
    void verifyCratePixels(int occupiedX, int vacantX, int y, float brightness) const;

private:
    ShaderProgram shader_;
    int aspectLocation_;
    int eyeLocation_;
    int rightLocation_;
    int upLocation_;
    int forwardLocation_;
    int centerLocation_;
    int sizeLocation_;
    int rotationLocation_;
    int brightnessLocation_;
    unsigned int vertexArray_ = 0;
    unsigned int vertexBuffer_ = 0;
    unsigned int indexBuffer_ = 0;
};
}

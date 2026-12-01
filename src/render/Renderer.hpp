#pragma once

#include "LightProbePass.hpp"
#include "ShaderProgram.hpp"
#include "ShadowPass.hpp"
#include "../math/Vec3.hpp"

namespace umbra {
class GuardAI;
struct CameraView;
struct SceneSnapshot;
struct Transform;

struct SceneOverlay {
    std::vector<Transform> markers;
    std::vector<Transform> scans;
    std::vector<Transform> exposedPoints;
    std::vector<Transform> blockedPoints;
    std::optional<std::uint32_t> viewingGuard;
};

class Renderer {
public:
    explicit Renderer(const std::filesystem::path& assetRoot);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void beginFrame(int width, int height, const CameraView& view) const;
    void drawBox(Vec3 center, Vec3 halfSize, float yaw = 0.0f, float brightness = 1.0f,
                 Vec3 tint = {1.0f, 1.0f, 1.0f}) const;
    void drawOpaqueScene(const SceneSnapshot& scene) const;
    void drawLitScene(int width, int height, const CameraView& view, const SceneSnapshot& scene,
                      const Transform& player, bool showDepth,
                      const std::vector<GuardAI>& guards, std::optional<Vec3> decoy,
                      const std::optional<Transform>& exhibit, const std::optional<Transform>& exit,
                      const SceneOverlay& overlay = {});
    bool captureLightProbes(const SceneSnapshot& scene, const Transform* players, int count);
    std::optional<LightProbeResult> pollLightProbes(const SceneSnapshot& scene);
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
    void drawGlass(const SceneSnapshot& scene) const;
    void renderShadowMap(const SceneSnapshot& scene, const Spotlight& spotlight,
                         const Transform* players, int count) const;
    bool submitLightProbes(const SceneSnapshot& scene, const Spotlight& spotlight,
                           const Transform* players, int count);

    ShaderProgram shader_;
    ShaderProgram depthShader_;
    ShaderProgram debugShader_;
    ShadowPass shadowPass_;
    LightProbePass lightProbePass_;
    SpotlightUniforms lightUniforms_;
    BoxUniforms boxUniforms_;
    BoxUniforms depthBoxUniforms_;
    int viewProjectionLocation_;
    int depthViewProjectionLocation_;
    int brightnessLocation_;
    int tintLocation_;
    int opacityLocation_;
    int useLightingLocation_;
    int debugDepthRangeLocation_;
    unsigned int vertexArray_ = 0;
    unsigned int vertexBuffer_ = 0;
    unsigned int indexBuffer_ = 0;
};
}

#pragma once

#include "ArtAssets.hpp"
#include "../app/Settings.hpp"
#include "../gameplay/NoiseActions.hpp"
#include "LightProbePass.hpp"
#include "PostProcess.hpp"
#include "ShaderProgram.hpp"
#include "ShadowPass.hpp"
#include "VolumetricLightPass.hpp"
#include "../scene/CharacterMotion.hpp"
#include "../scene/EventParticles.hpp"
#include "../math/Vec3.hpp"

namespace umbra {
class GuardAI;
struct CameraView;
struct SceneSnapshot;
struct Transform;

struct SceneOverlay {
    std::vector<Transform> markers;
    std::vector<SceneLight> monitorEmitters;
    std::vector<Transform> exposedPoints;
    std::vector<Transform> blockedPoints;
    std::optional<std::uint32_t> viewingGuard;
    const std::vector<EventParticle>* particles = nullptr;
    CharacterPose playerPose;
    std::vector<CharacterPose> guardPoses;
    bool presentation = false;
    bool frameDisplayCover = false;
    float waterTime = 0;
    const std::vector<SceneLight>* environmentLights = nullptr;
    EnvironmentOptions environment;
    const EventParticles* environmentEvents = nullptr;
    std::optional<Vec3> exhibitCenter;
    float glowPhase = 0;
    Vec3 danger{}; // screen offset in pixels and vignette strength
};

struct ShadowStats {
    int updated = 0;
    int reused = 0;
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
    void drawOpaqueScene(const SceneSnapshot& scene, float eyeHeight = 0.0f) const;
    static bool intersectsCamera(const Transform& bounds, const CameraView& view, float aspect);
    void drawMissionVase(int width, int height, int x, int y, int size, float angle, float opacity);
    void drawLitScene(int width, int height, const CameraView& view, const SceneSnapshot& scene,
                      const Transform& player, bool showDepth,
                      const std::vector<GuardAI>& guards, std::optional<DecoyPose> decoy,
                      const std::optional<Transform>& exhibit, const std::optional<Transform>& exit,
                      const SceneOverlay& overlay = {}, const SceneBoxes* cameraBoxes = nullptr);
    bool captureLightProbes(const SceneSnapshot& scene, const Transform* players, int count);
    std::optional<LightProbeResult> pollLightProbes(const SceneSnapshot& scene);
    void setShadowCaching(bool enabled) { shadowCaching_ = enabled; }
    void setVolumetricLighting(bool enabled) { volumetricLighting_ = enabled; }
    void setPostProcessing(bool enabled) { postProcessing_ = enabled; }
    void setPostEffects(PostEffects effects) { postEffects_ = effects; }
    void setWallLamp(bool enabled) { wallLamp_ = enabled; }
#ifdef UMBRA_TEST_BUILD
    void setMuseumArt(bool enabled) { museumArt_ = enabled; }
#endif
    void prepareRegionalReflections() {
        for (std::size_t i = 0; i < environmentNames.size(); ++i)
            art_.regionalEnvironment(static_cast<Environment>(i));
    }
    void setNightLook(bool enabled) { nightLookEnabled_ = enabled; }
    void setSurfaceDetail(bool enabled) { pbrEnabled_ = enabled; }
    void setDecorationBatch(int batch) { decorationBatch_ = batch; }
    void setDecorationInstancing(bool enabled) { decorationInstancing_ = enabled; }
    void setOutline(bool enabled) { outline_ = enabled; }
    std::optional<double> occlusionGpuMilliseconds() { return postProcess_.occlusionGpuMilliseconds(); }
    std::optional<double> outlineGpuMilliseconds() { return postProcess_.outlineGpuMilliseconds(); }
    void setGeometryPreview(bool enabled) { geometryPreview_ = enabled; }
    void setMaterialComparison(bool normalMaps, bool roughnessOverride) {
        normalMaps_ = normalMaps;
        roughnessOverride_ = roughnessOverride;
    }
    void setGalleryComparison(bool masks, bool reflections) {
        roughnessMasks_ = masks;
        reflections_ = reflections;
    }
    ShadowStats shadowStats() const { return shadowStats_; }
    std::optional<double> shadowGpuMilliseconds() { return shadowPass_.gpuMilliseconds(); }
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
        int pitch;
    };
    void setPose(const Transform& transform, const BoxUniforms& uniforms, float pitch = 0.0f) const;
    void drawGeometry(const Transform& transform, const BoxUniforms& uniforms) const;
    void drawSurface(const Transform& transform, MeshKind mesh, MaterialKind material,
                     float brightness = 1.0f, float pitch = 0.0f, Vec3 tint = {1, 1, 1}) const;
    void drawSceneBox(const SceneBox& box) const;
    void drawOptic(const SceneLight& light, bool handheld) const;
    void drawCharacter(Vec3 feet, float yaw, float height, CharacterPose pose, bool guard) const;
    void prepareGeometry(int width, int height, const CameraView& view, bool hdr) const;
    void drawEnvironment(const SceneOverlay& overlay, const CameraView& view, float aspect,
                         const SceneBoxes& surfaces, const SceneLight* moon, int moonSlot,
                         const ShadowMatrices& matrices) const;
    void drawParticles(const std::vector<EventParticle>& particles, const CameraView& view) const;
    void drawOpaqueBoxes(const SceneBoxes& boxes, float eyeHeight, bool frameDisplayCover = false) const;
    void drawGlass(const SceneBoxes& boxes, const CameraView& view, float aspect) const;
    bool decorVisible(const SceneBox& box, const CameraView& view, float aspect) const;
    void drawDecorations(const SceneBoxes& boxes, const CameraView& view, float aspect) const;
    void drawFountainWater(const SceneBoxes& boxes, const CameraView& view, float aspect, float waterTime) const;
    void appendActorShadows(const SceneSnapshot& scene, const ShadowMatrices& matrices, const Transform& player,
                            const std::vector<GuardAI>& guards, const SceneOverlay& overlay);
    void renderMoonCasters(const SceneSnapshot& scene, const ShadowMatrix& matrix, const Transform& player,
                           const std::vector<GuardAI>& guards, const SceneOverlay& overlay);
    ShadowMatrices updateShadows(const SceneSnapshot& scene, const Transform* players, int count,
                                 bool showDepth = false);
    bool submitLightProbes(const SceneSnapshot& scene, const ShadowMatrices& matrices,
                           const Transform* players, int count);

    struct CachedShadow {
        bool valid = false;
        std::uint32_t lightId = 0;
        ShadowMatrix matrix{};
        std::vector<Transform> casters;
    };

    ShaderProgram shader_;
    ShaderProgram depthShader_;
    ShaderProgram debugShader_;
    ShaderProgram vaseShader_;
    ShaderProgram environmentShader_;
    int envMatrix_, envRight_, envUp_, envClock_, envOrigin_, envKind_, envDepth_, envClip_, envWind_;
    int envShadow_, envMoonMatrix_, envMoonSlot_, envMoonRay_;
    ShadowPass shadowPass_;
#ifdef UMBRA_TEST_BUILD
    ShadowPass artMoonShadow_{1, 2048};
#endif
    LightProbePass lightProbePass_;
    VolumetricLightPass volumetricPass_;
    PostProcess postProcess_;
    ArtAssets art_;
    LightUniforms lightUniforms_;
    std::array<CachedShadow, maxSceneLights> shadowCache_;
    std::uint64_t shadowGeneration_ = 0;
    bool shadowCaching_ = true;
    bool volumetricLighting_ = false;
    bool postProcessing_ = false;
    bool wallLamp_ = true;
#ifdef UMBRA_TEST_BUILD
    bool museumArt_ = false;
#else
    static constexpr bool museumArt_ = false;
#endif
    bool nightLookEnabled_ = true;
    bool outline_ = true;
    bool pbrEnabled_ = true;
    bool decorationInstancing_ = true;
    int decorationBatch_ = 4;
    std::optional<RegionLook> look_;
    bool geometryPreview_ = false;
    bool normalMaps_ = true;
    bool roughnessMasks_ = true;
    bool reflections_ = true;
    bool roughnessOverride_ = false;
    PostEffects postEffects_;
    ShadowStats shadowStats_;
    BoxUniforms boxUniforms_;
    BoxUniforms depthBoxUniforms_;
    int viewProjectionLocation_;
    int depthViewProjectionLocation_;
    int brightnessLocation_;
    int tintLocation_;
    int opacityLocation_;
    int useLightingLocation_;
    int hdrLocation_;
    int separateAmbientLocation_;
    int emissionLocation_;
    int cameraLocation_;
    int accentPosition_;
    int accentRadiance_;
    int accentWall_;
    int useMaterialLocation_;
    int artMoonLocation_;
    int printedLocation_;
    int courtyardGroundLocation_;
    int worldPavingLocation_;
    int surfaceLocation_;
    int lookLocation_;
    int lookTintLocation_;
    int lookAmbientLocation_;
    int lookBounceLocation_;
    int actorRimLocation_;
    int objectWoodLocation_;
    int finishLocation_;
    int finishOptionsLocation_;
    int breezeLocation_, plantLocation_;
    int decoratingLocation_;
    int decorEmissionSwatchLocation_;
    int fountainWaterLocation_;
    int waterTimeLocation_;
    int roughnessMaskLocation_;
    int displayFinishLocation_;
    int environmentLocation_;
    int reflectionMixLocation_;
    int debugDepthRangeLocation_;
    int debugDepthLayerLocation_;
    unsigned int vertexArray_ = 0;
    unsigned int vertexBuffer_ = 0;
    unsigned int indexBuffer_ = 0;
};
}

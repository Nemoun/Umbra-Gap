#pragma once

#include "Input.hpp"
#include "ThirdPersonCamera.hpp"
#include "Window.hpp"
#include "../gameplay/GrabInteraction.hpp"
#include "../gameplay/GameSession.hpp"
#include "../gameplay/GuardAI.hpp"
#include "../gameplay/Monitor.hpp"
#include "../gameplay/PlayerController.hpp"
#include "../render/Renderer.hpp"
#include "../scene/World.hpp"
#include "../ui/SessionPanel.hpp"

namespace umbra {
enum class RunMode {
    Interactive, SmokeTest, Milestone2Test, Milestone3Test, Milestone4Test, Milestone5Test,
    Milestone6Test, Milestone7Test, Milestone8Test, Milestone9Test, Milestone10Test, Milestone11Test,
    Milestone12Test, Milestone13Test, Milestone14Test, Milestone15Test, Milestone16Test, Milestone17Test,
    Milestone18Test, Milestone19Test, Milestone20Test, Milestone22Test, Milestone23Test, Milestone24Test, Milestone27bTest,
    Milestone28Test, Milestone30Test
};

struct GrayboxOptions {
    std::string region;
    bool unlock = false;
};

class Application {
public:
    explicit Application(RunMode mode, std::optional<GrayboxOptions> graybox = std::nullopt, bool museumV2 = false);
    void run();

private:
    void advance(double elapsed, const InputActions& actions);
    bool shouldQuit(const InputActions& actions) const;
    void drawFrame(int width, int height, bool useLighting = true);
    void drawTestCube(int width, int height) const;
    void verifyMilestone2();
    void verifyMilestone3();
    void verifyMilestone4();
    void verifyMilestone5();
    void verifyMilestone6();
    void verifyMilestone7();
    void verifyMilestone8();
    void verifyMilestone9();
    void verifyMilestone10();
    void verifyMilestone11();
    void verifyMilestone12();
    void verifyMilestone13();
    void verifyMilestone14();
    void verifyMilestone15();
    void verifyMilestone16();
    void verifyMilestone17();
    void verifyMilestone18();
    void verifyMilestone19();
    void verifyMilestone20();
    void verifyMilestone22();
    void verifyMilestone23();
    void verifyMilestone24();
    void verifyMilestone27b();
    void verifyMilestone28();
    void verifyMilestone30();
    Transform playerTransform() const;
    void updateGuards(const StepSounds& sounds);
    void addFlashlights(SceneLights& lights) const;
    void addMonitorLights(SceneLights& lights) const;
    SceneLights activeLights() const;
    SceneLights activeLights(const LevelRegion* region, Vec3 feet) const;
    bool playingV2() const { return levelName_ == "museum-v2-play"; }
    std::optional<Vec3> aimedLamp() const;
    CameraView currentView(const Transform& player) const;
    bool caseSwitchInReach() const;
    void visitCaseSwitchForTest();
    void distractLookoutForTest();
    bool caseOpen_ = false;
    float caseLiftProgress_ = 1.0f;
    float caseLiftStartY_ = 0.0f;
    bool canCollectExhibit() const;
    bool usesSession() const;
    std::optional<std::size_t> switchTarget() const;
    Monitor& monitorFor(const MonitorSwitch& device);
    const Monitor& monitorFor(const MonitorSwitch& device) const;
    SceneOverlay sceneOverlay(const SceneSnapshot& scene, const Transform& player) const;
    void drawDebugPanel(int width, int height);
    void drawSessionPanel(int width, int height);
    void resetPlayer();
    void updateExposureTitle(double now);
    LevelDefinition readLevel(const std::string& name) const;
    void buildGrayboxRegions();
    SceneBoxes grayboxCameraBoxes(const SceneBoxes& boxes, const CameraView& view, float aspect) const;

    struct GrayboxRegion {
        Transform bounds;
        std::vector<std::size_t> indices;
    };

    RunMode mode_;
    std::filesystem::path assetRoot_;
    std::optional<GrayboxOptions> graybox_;
    bool museumV2_;
    std::vector<GrayboxRegion> grayboxRegions_;
    bool cullGraybox_ = true;
    std::string levelName_ = "exhibition";
    Window window_;
    Renderer renderer_;
    SessionPanel panel_{assetRoot_};
    SessionPanel debugPanel_{assetRoot_};
    GameSession session_;
    ThirdPersonCamera camera_;
    PlayerController player_;
    World world_;
    CollisionWorld collision_{world_.boxes()};
    GrabInteraction grab_;
    NoiseActions noises_;
    EventParticles particles_;
    std::vector<GuardAI> guards_;
    CharacterMotion playerMotion_;
    std::vector<CharacterMotion> guardMotions_;
    std::vector<Monitor> monitors_;
    bool holdPatrol_ = false;
    double accumulator_ = 0.0;
    bool moveCratePending_ = false;
    bool interactPending_ = false;
    bool decoyPending_ = false;
    bool resetScenePending_ = false;
    bool switchLevelPending_ = false;
    bool toggleLightPending_ = false;
    bool fixedCamera_ = false;
    bool showShadowDepth_ = false;
    bool showExposure_ = false;
    bool showDebug_ = false;
    bool shadowCaching_ = true;
    bool showShadowStats_ = false;
    bool volumetricLighting_ = true;
    bool outline_ = true;
    PostEffects postEffects_;
    bool wallLamp_ = true;
    bool comparingWallLamps_ = false;
    bool normalMaps_ = true;
    bool masks_ = true;
    bool reflections_ = true;
    bool roughnessOverride_ = false;
    std::optional<std::size_t> guardView_;
    double nextExposureTitleUpdate_ = 0.0;
    PlayerExposure playerExposure_;
};
}

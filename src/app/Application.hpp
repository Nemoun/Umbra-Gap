#pragma once

#include "Input.hpp"
#include "../audio/GameAudio.hpp"
#include "ThirdPersonCamera.hpp"
#include "CameraSequence.hpp"
#include "Window.hpp"
#include "../gameplay/GrabInteraction.hpp"
#include "../gameplay/GameSession.hpp"
#include "../gameplay/GuardAI.hpp"
#include "../gameplay/Monitor.hpp"
#include "../gameplay/PlayerController.hpp"
#include "../render/Renderer.hpp"
#include "../scene/World.hpp"
#include "../ui/SessionPanel.hpp"
#include "../ui/TitleMenu.hpp"
#include "../ui/GameHud.hpp"
#include "../ui/WorldHud.hpp"

namespace umbra {
enum class RunMode {
    Interactive, SmokeTest,
#ifdef UMBRA_TEST_BUILD
    Milestone2Test, Milestone3Test, Milestone4Test, Milestone5Test,
    Milestone6Test, Milestone7Test, Milestone8Test, Milestone9Test, Milestone10Test, Milestone11Test,
    Milestone12Test, Milestone13Test, Milestone14Test, Milestone15Test, Milestone16Test, Milestone17Test,
    Milestone18Test, Milestone19Test, Milestone20Test, Milestone22Test, Milestone23Test, Milestone24Test, Milestone27bTest,
    Milestone28Test, Milestone30Test, Milestone31aTest, Milestone31bTest, Milestone31cTest, Milestone31dTest, Milestone31eTest,
    Milestone32aTest, Milestone32bTest, Milestone32cTest, Milestone32dTest, Milestone32eTest
#endif
};

#ifdef UMBRA_TEST_BUILD
struct GrayboxOptions {
    std::string region;
    bool unlock = false;
};
#endif

class Application {
public:
#ifdef UMBRA_TEST_BUILD
    explicit Application(RunMode mode, std::optional<GrayboxOptions> graybox = std::nullopt, bool museumV2 = false);
#else
    explicit Application(RunMode mode);
#endif
    void run();

private:
    void advance(double elapsed, InputActions actions);
    void applySettings();
    void saveSettings();
    bool shouldQuit(const InputActions& actions) const;
    void drawGameHud(int width, int height);
    void drawScreen(int width, int height);
    void drawTitleScene(int width, int height);
    void drawFrame(int width, int height, bool useLighting = true);
    void drawTestCube(int width, int height) const;
#ifdef UMBRA_TEST_BUILD
    void visitCaseSwitchForTest();
    void distractLookoutForTest();
    void runChecks();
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
    void verifyMilestone31a();
    void verifyMilestone31b();
    void verifyMilestone31c();
    void verifyMilestone31d();
    void verifyMilestone31e();
    void verifyMilestone32a();
    void verifyMilestone32b();
    void verifyMilestone32c();
    void verifyMilestone32d();
    void verifyMilestone32e();
#endif
    Transform playerTransform() const;
    void updateGuards(const StepSounds& sounds);
    void addFlashlights(SceneLights& lights) const;
    void addMonitorLights(SceneLights& lights) const;
    SceneLights activeLights() const;
    SceneLights activeLights(const LevelRegion* region, Vec3 feet) const;
#ifdef UMBRA_TEST_BUILD
    bool playingV2() const { return levelName_ == "museum-v2-play"; }
#else
    static constexpr bool playingV2() { return true; }
#endif
    std::optional<Vec3> assistedLamp(const CameraView& view, ObjectId* fixture) const;
    std::optional<Vec3> aimedLamp(ObjectId* fixture = nullptr) const;
    void addInteractionPrompt();
    CameraView currentView(const Transform& player) const;
    bool caseSwitchInReach() const;
    bool caseOpen_ = false;
    float caseLiftProgress_ = 1.0f;
    double collectedAt_ = -1;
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
#ifdef UMBRA_TEST_BUILD
    std::optional<GrayboxOptions> graybox_;
    bool museumV2_;
#else
    static constexpr bool graybox_ = false;
#endif
    std::vector<GrayboxRegion> grayboxRegions_;
    bool cullGraybox_ = true;
    std::string levelName_ = "exhibition";
    Window window_;
    Renderer renderer_;
    GameAudio audio_;
    void updateAudio();
    UiCanvas canvas_{assetRoot_};
    SessionPanel panel_{assetRoot_, canvas_};
    SessionPanel debugPanel_{assetRoot_, canvas_};
    TitleMenu titleMenu_;
    GameHud hud_;
    WorldHud worldHud_;
    enum class ActionKind { Shutdown, Lift, Collect, Grab, Release };
    struct Interaction {
        ActionKind kind;
        ObjectId id;
        std::size_t deviceIndex = 0;
    };
    std::optional<Interaction> interaction() const;
    bool exhibitInReach() const;
    std::optional<Interaction> lastInteraction_;
    double actionTime_ = 0;
    Settings settings_;
    std::filesystem::path settingsFile_;
    int windowX_ = 0, windowY_ = 0, windowWidth_ = 960, windowHeight_ = 540;
    GameSession session_;
    ThirdPersonCamera camera_;
    CameraSequence sequence_;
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

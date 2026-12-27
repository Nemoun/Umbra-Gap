#include "Application.hpp"
#include "../ui/MenuText.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace umbra {
namespace {
constexpr double fixedStep = 1.0 / 60.0;
constexpr float lampReach = 6.5f;
constexpr double maxFrameTime = 0.25;
constexpr CameraView fixedSceneView{{0.0f, 10.0f, -2.0f}, {1.0f, 0.0f, 0.0f},
                                    {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};

#ifdef UMBRA_TEST_BUILD
const char* areaName(const std::string& level, Vec3 feet) {
    if (level == "museum") {
        if (feet.x > 7.8f) return feet.z < -7.8f ? "Loading overlook" : "Conservation workshop";
        if (feet.z < -7.8f) return "Loading bay";
        return feet.z > 6.8f ? "Courtyard" : feet.z > 1.5f ? "Reception" : "Exhibition";
    }
    return level == "courtyard" ? "Courtyard" : "Exhibition";
}
#endif
std::filesystem::path assetDirectory() {
    std::wstring executable(256, L'\0');
    while (true) {
        const auto size = static_cast<DWORD>(executable.size());
        const DWORD length = GetModuleFileNameW(nullptr, executable.data(), size);
        if (length == 0) {
            throw std::runtime_error("Cannot determine executable directory");
        }
        if (length < size) {
            executable.resize(length);
            return std::filesystem::path(executable).parent_path() / "assets";
        }
        executable.resize(executable.size() * 2);
    }
}
}

#ifdef UMBRA_TEST_BUILD
Application::Application(RunMode mode, std::optional<GrayboxOptions> graybox, bool museumV2)
    : mode_(mode), assetRoot_(assetDirectory()), graybox_(std::move(graybox)), museumV2_(museumV2),
      levelName_(graybox_ ? "museum-v2" : museumV2_ ? "museum-v2-play" : (mode == RunMode::Interactive || mode == RunMode::Milestone13Test ||
                  mode == RunMode::Milestone14Test || mode == RunMode::Milestone15Test ||
                  mode == RunMode::Milestone17Test || mode == RunMode::Milestone18Test ||
                  (mode == RunMode::Milestone19Test || mode == RunMode::Milestone20Test || mode == RunMode::Milestone22Test || mode == RunMode::Milestone23Test || mode == RunMode::Milestone24Test) ? "museum" : "exhibition")),
      window_(mode != RunMode::Interactive), renderer_(assetRoot_), session_(usesSession()),
      world_(readLevel(levelName_)) {
#else
Application::Application(RunMode mode)
    : mode_(mode), assetRoot_(assetDirectory()), levelName_("museum-v2-play"),
      window_(mode == RunMode::SmokeTest), renderer_(assetRoot_), session_(true),
      world_(readLevel(levelName_)) {
#endif
    resetPlayer();
    if (graybox_ || playingV2()) buildGrayboxRegions();
#ifdef UMBRA_TEST_BUILD
    const bool useArt = !graybox_ && !playingV2() && (mode == RunMode::Interactive || mode == RunMode::Milestone18Test ||
                        mode == RunMode::Milestone19Test || mode == RunMode::Milestone20Test || mode == RunMode::Milestone22Test || mode == RunMode::Milestone23Test || mode == RunMode::Milestone24Test);
    const bool usePost = useArt || mode == RunMode::Milestone17Test;
    volumetricLighting_ = usePost || playingV2() || mode == RunMode::Milestone16Test;
    renderer_.setVolumetricLighting(volumetricLighting_);
    renderer_.setPostProcessing(usePost || playingV2());
    renderer_.setMuseumArt(useArt);
    renderer_.setGeometryPreview(graybox_.has_value());
#else
    renderer_.setVolumetricLighting(true);
    renderer_.setPostProcessing(true);
#endif
    renderer_.setPostEffects(postEffects_);
    if (playingV2()) {
        renderer_.prepareRegionalReflections();
        const auto& routes = world_.definition().guards;
        const auto guard = std::find_if(routes.begin(), routes.end(),
            [](const GuardRoute& route) { return route.flashlight.has_value(); });
        if (guard == routes.end()) throw std::runtime_error("Missing museum patrol");
        titleMenu_.initialize(*guard);
        if (mode_ == RunMode::Interactive) {
            settingsFile_ = Settings::localPath();
            settings_ = Settings::load(settingsFile_);
            applySettings();
        }
    }
    updateExposureTitle(0.0);
}

LevelDefinition Application::readLevel(const std::string& name) const {
#ifdef UMBRA_TEST_BUILD
    if (name == "museum-v2-play") return loadLevel(assetRoot_ / "levels/museum.json", name);
    const auto file = name == "museum-v2" ? "graybox.json" : "legacy.json";
    auto level = loadLevel(assetRoot_.parent_path() / file, name);
    if (graybox_ && !graybox_->region.empty()) {
        const auto region = std::find_if(level.regions.begin(), level.regions.end(),
            [this](const LevelRegion& candidate) { return candidate.name == graybox_->region; });
        if (region == level.regions.end()) throw std::runtime_error("Unknown graybox region: " + graybox_->region);
        level.playerSpawn = region->spawn;
    }
    return level;
#else
    return loadLevel(assetRoot_ / "levels/museum.json", name);
#endif
}

void Application::buildGrayboxRegions() {
    grayboxRegions_.clear();
    const auto& boxes = world_.boxes();
    for (const auto& region : world_.definition().regions) {
        if (region.geometry.empty()) continue;
        GrayboxRegion group{};
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            const auto& box = boxes[i];
            if (std::find(region.geometry.begin(), region.geometry.end(), box.id) == region.geometry.end()) continue;
            const auto [c, h, yaw] = box.transform;
            if (group.indices.empty()) {
                group.bounds = box.transform;
            } else {
                const auto [center, half, rotation] = group.bounds;
                const Vec3 min{std::min(center.x - half.x, c.x - h.x), std::min(center.y - half.y, c.y - h.y),
                               std::min(center.z - half.z, c.z - h.z)};
                const Vec3 max{std::max(center.x + half.x, c.x + h.x), std::max(center.y + half.y, c.y + h.y),
                               std::max(center.z + half.z, c.z + h.z)};
                group.bounds = {{(min.x + max.x) / 2, (min.y + max.y) / 2, (min.z + max.z) / 2},
                                {(max.x - min.x) / 2, (max.y - min.y) / 2, (max.z - min.z) / 2}};
            }
            group.indices.push_back(i);
        }
        grayboxRegions_.push_back(std::move(group));
    }
}

SceneBoxes Application::grayboxCameraBoxes(const SceneBoxes& boxes, const CameraView& view, float aspect) const {
    // Preserve original submission order for transparency. Ungrouped objects
    // include movable props and always use the current world snapshot.
    std::vector<bool> candidate(boxes.size(), true);
    for (const auto& group : grayboxRegions_) {
        if (!Renderer::intersectsCamera(group.bounds, view, aspect)) {
            for (const auto index : group.indices) candidate[index] = false;
        }
    }
    SceneBoxes visible;
    visible.reserve(boxes.size());
    for (std::size_t i = 0; i < boxes.size(); ++i) {
        const auto& box = boxes[i];
        if (candidate[i] && (box.transform.yaw != 0 || Renderer::intersectsCamera(box.transform, view, aspect))) {
            visible.push_back(box);
        }
    }
    return visible;
}

void Application::resetPlayer() {
    audio_.reset();
    sequence_ = {};
    hud_ = {};
    worldHud_ = {};
    lastInteraction_.reset();
    caseOpen_ = !world_.definition().caseSwitch;
    caseLiftProgress_ = 1.0f;
    collectedAt_ = -1;
#ifdef UMBRA_TEST_BUILD
    if (graybox_ && graybox_->unlock && !caseOpen_) {
        caseOpen_ = true;
        auto glass = world_.transform(ObjectId::DisplayGlass);
        glass.center.y += 2.2f;
        world_.setTransform(ObjectId::DisplayGlass, glass);
    }
#endif
    const auto& spawn = world_.definition().playerSpawn;
    player_.spawn(spawn.position, spawn.yaw);
    world_.updateRegion(player_.position());
    if (playingV2()) holdPatrol_ = false;
    const bool firstPerson = camera_.firstPerson();
    camera_ = {};
    if (firstPerson) camera_.togglePerspective();
    camera_.face(3.14159265358979323846f - spawn.yaw);
    guards_.clear();
    guardView_.reset();
    for (const auto& route : world_.definition().guards) {
        guards_.emplace_back(route);
    }
    playerMotion_ = {};
    guardMotions_.assign(guards_.size(), {});
    monitors_.clear();
    for (const auto& monitor : world_.definition().monitors) {
        monitors_.emplace_back(monitor);
    }
}

void Application::applySettings() {
    postEffects_.ambientOcclusion = settings_.ambientOcclusion;
    postEffects_.bloom = settings_.bloom;
    volumetricLighting_ = settings_.volumetric;
    outline_ = settings_.outline;
    renderer_.setPostEffects(postEffects_);
    renderer_.setVolumetricLighting(volumetricLighting_);
    renderer_.setOutline(outline_);
    audio_.configure(settings_.sound,settings_.environment.ambience);
    panel_.hudScale = settings_.hudScale*.01f;
    auto window = window_.handle();
    if (mode_ != RunMode::Interactive || settings_.fullscreen == bool(glfwGetWindowMonitor(window))) return;
    if (settings_.fullscreen) {
        auto monitor = glfwGetPrimaryMonitor();
        auto video = monitor ? glfwGetVideoMode(monitor) : nullptr;
        if (!video) {
            settings_.fullscreen = false;
            return;
        }
        glfwGetWindowPos(window, &windowX_, &windowY_);
        glfwGetWindowSize(window, &windowWidth_, &windowHeight_);
        glfwSetWindowMonitor(window, monitor, 0, 0, video->width, video->height, video->refreshRate);
    } else {
        glfwSetWindowMonitor(window, nullptr, windowX_, windowY_, windowWidth_, windowHeight_, GLFW_DONT_CARE);
    }
    settings_.fullscreen = glfwGetWindowMonitor(window) != nullptr;
}

void Application::saveSettings() {
    if (mode_ != RunMode::Interactive && settingsFile_.empty()) return;
    titleMenu_.saveFailed = !settings_.save(settingsFile_);
    if (titleMenu_.saveFailed) std::fprintf(stderr, "Unable to save game settings\n");
}

void Application::run() {
    std::printf("OpenGL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    GLFWwindow* window = window_.handle();
    int width, height;
    if (mode_ == RunMode::SmokeTest) {
        glfwGetFramebufferSize(window, &width, &height);
        drawTestCube(width, height);
        renderer_.verifyDepth(width, height);
        if (playingV2()) {
            drawScreen(width, height);
            InputActions start;
            start.confirm = true;
            advance(fixedStep, start);
            drawScreen(width, height);
            advance(fixedStep, start);
            if (sequence_.active()) {
                drawScreen(width, height);
                advance(fixedStep, start);
            }
            advance(fixedStep, {});
            drawFrame(width, height);
            glFinish();
            drawFrame(width, height);
            if (!session_.playing() || !world_.region() || !playerExposure_.usesGpu() || glGetError() != GL_NO_ERROR)
                throw std::runtime_error("Museum startup or GPU probes failed");
        }
        return;
    }
#ifdef UMBRA_TEST_BUILD
    if (mode_ != RunMode::Interactive) {
        runChecks();
        return;
    }
#endif

    if (playingV2()) {
        audio_.load(assetRoot_/"audio");
        if (!audio_.open()) std::fprintf(stderr,"No audio output device available.\n");
    }
    Input input(window);
    double lastTime = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        const InputActions actions = input.sample();
        if (glfwWindowShouldClose(window) || shouldQuit(actions)) {
            break;
        }

        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0 || glfwGetWindowAttrib(window, GLFW_ICONIFIED)) {
            accumulator_ = 0.0;
            audio_.pump(true);
            glfwWaitEventsTimeout(0.1);
            lastTime = glfwGetTime();
            continue;
        }

        const double now = glfwGetTime();
        advance(now - lastTime, actions);
        if (playingV2()) updateAudio();
        input.captureCursor(session_.playing() && !sequence_.active());
        lastTime = now;
        glfwGetFramebufferSize(window, &width, &height);
        if (width <= 0 || height <= 0) continue;
        drawScreen(width, height);
        updateExposureTitle(now);
        glfwSwapBuffers(window);
    }
}

void Application::updateAudio() {
    const auto region = world_.region();
    const auto listener = sequence_.active() ? sequence_.view(currentView(playerTransform())).eye
                                              : playerTransform().center;
    float hum = 0;
    for (const auto& monitor : monitors_) {
        const auto& source = monitor.definition();
        if (monitor.active() && region &&
            std::find(region->monitors.begin(),region->monitors.end(),source.id)!=region->monitors.end())
            hum = std::max(hum,GameAudio::attenuation(listener,source.position,10));
    }
    audio_.listen(region ? std::string_view(region->name) : std::string_view{},listener,hum,
                  session_.playing() || sequence_.active());
    audio_.pump(session_.state()==SessionState::Paused || comparingWallLamps_);
}

bool Application::shouldQuit(const InputActions& actions) const {
    return (session_.state() == SessionState::Title && actions.pause && titleMenu_.home()) ||
           (!session_.playing() && actions.quit);
}

void Application::advance(double elapsed, InputActions actions) {
    const auto state = session_.state();
    bool returnHome = false;
    if (sequence_.active() && state != SessionState::Paused) {
        if (state == SessionState::Escaped || (!actions.pause && !actions.resetScene)) {
            sequence_.advance(elapsed, actions.confirm);
            return;
        }
    }
    if (playingV2() && state == SessionState::Failed) hud_.fadeShake(float(elapsed));
    if (playingV2() && state == SessionState::Failed && playerMotion_.pose().gesture == Gesture::Shock) {
        // A short cosmetic reaction after the game clock and all AI have stopped.
        for (double left = std::min(elapsed,.1); left > 0; left -= fixedStep) {
            playerMotion_.animate({player_.position(),{},player_.yaw(),player_.crouching()},
                                  float(std::min(left,fixedStep)));
        }
    }
    if (playingV2() && !session_.playing()) {
        if (session_.finished()) titleMenu_.showResult();
        const float dt = static_cast<float>(std::clamp(elapsed, 0.0, 0.1));
        if (state == SessionState::Title && dt > 0) titleMenu_.animate(dt);
        using Action = TitleMenu::Action;
        const auto action = titleMenu_.update(dt, actions, settings_);
        switch (action) {
        case Action::Start:
            titleMenu_.open(TitleMenu::Page::Home);
            session_.restart();
            if (settings_.environment.opening) sequence_.startOpening();
            nextExposureTitleUpdate_ = 0;
            return;
        case Action::Quit:
            glfwSetWindowShouldClose(window_.handle(), GLFW_TRUE);
            return;
        case Action::Changed:
            applySettings();
            saveSettings();
            return;
        case Action::Resume:
            session_.togglePause();
            return;
        case Action::Restart:
        case Action::ReturnHome:
            returnHome = action == Action::ReturnHome;
            titleMenu_.open(TitleMenu::Page::Home);
            actions = {};
            actions.resetScene = true;
            break;
        case Action::None: return;
        }
    } else if (state == SessionState::Title) {
        if (actions.confirm) session_.restart();
        return;
    }
    if (playingV2() && state == SessionState::Playing && (comparingWallLamps_ || actions.toggleWallLamp)) {
        // Stop before queueing any movement, camera, interaction or timer changes.
        accumulator_ = 0;
        interactPending_ = decoyPending_ = false;
        if (actions.toggleWallLamp || actions.pause || actions.resetScene) {
            comparingWallLamps_ = !comparingWallLamps_ && !actions.pause && !actions.resetScene;
            renderer_.setWallLamp(!comparingWallLamps_);
            nextExposureTitleUpdate_ = 0;
        }
        if (!actions.pause && !actions.resetScene) return;
    }
    if (actions.pause && (state == SessionState::Playing || state == SessionState::Paused)) {
        session_.togglePause();
        if (playingV2()) titleMenu_.open(TitleMenu::Page::Pause);
        nextExposureTitleUpdate_ = 0;
        accumulator_ = 0.0;
        interactPending_ = false;
        decoyPending_ = false;
        moveCratePending_ = false;
        toggleLightPending_ = false;
        switchLevelPending_ = false;
        resetScenePending_ = false;
        return;
    }
    if (!session_.playing() && !actions.resetScene &&
        !(actions.confirm && (state == SessionState::Failed || state == SessionState::Escaped))) {
        return;
    }
    if (actions.toggleDebug) {
        showDebug_ = !showDebug_;
        nextExposureTitleUpdate_ = 0;
    }
    if (actions.guardView && !guards_.empty()) {
        const std::size_t next = guardView_ ? *guardView_ + 1 : 0;
        guardView_ = next < guards_.size() ? std::optional<std::size_t>{next} : std::nullopt;
    }
#ifdef UMBRA_TEST_BUILD
    moveCratePending_ = !graybox_ && !playingV2() && (moveCratePending_ != actions.moveCrate);
    interactPending_ = (!graybox_ || graybox_->unlock) && !guardView_ && (interactPending_ != actions.interact);
    decoyPending_ = !graybox_ && !guardView_ && (decoyPending_ || actions.throwDecoy);
    switchLevelPending_ = !graybox_ && (switchLevelPending_ != actions.switchLevel);
    toggleLightPending_ = !graybox_ && !playingV2() && (toggleLightPending_ != actions.toggleLight);
    if (actions.holdPatrol && !playingV2()) {
        holdPatrol_ = !holdPatrol_;
        nextExposureTitleUpdate_ = 0.0;
    }
#else
    interactPending_ = !guardView_ && (interactPending_ != actions.interact);
    decoyPending_ = !guardView_ && (decoyPending_ || actions.throwDecoy);
#endif
    resetScenePending_ = resetScenePending_ || actions.resetScene || !session_.playing();
    fixedCamera_ = fixedCamera_ != actions.toggleFixedCamera;
    if (actions.togglePerspective) {
        camera_.togglePerspective();
        fixedCamera_ = false;
        guardView_.reset();
        nextExposureTitleUpdate_ = 0.0;
    }
    showShadowDepth_ = showShadowDepth_ != actions.toggleShadowDepth;
    if (actions.toggleVolumetricLighting) {
        volumetricLighting_ = !volumetricLighting_;
        renderer_.setVolumetricLighting(volumetricLighting_);
        nextExposureTitleUpdate_ = 0.0;
    }
    if (actions.toggleAmbientOcclusion || actions.toggleBloom || actions.toggleToneMapping) {
        postEffects_.ambientOcclusion ^= actions.toggleAmbientOcclusion;
        postEffects_.bloom ^= actions.toggleBloom;
        postEffects_.toneMapping ^= actions.toggleToneMapping;
        renderer_.setPostEffects(postEffects_);
        nextExposureTitleUpdate_ = 0.0;
    }
    if (playingV2() && actions.toggleOutline) {
        outline_ = !outline_;
        renderer_.setOutline(outline_);
        nextExposureTitleUpdate_ = 0.0;
    }
    if (playingV2() && (actions.toggleVolumetricLighting || actions.toggleAmbientOcclusion ||
                        actions.toggleBloom || actions.toggleOutline)) {
        settings_.volumetric = volumetricLighting_;
        settings_.ambientOcclusion = postEffects_.ambientOcclusion;
        settings_.bloom = postEffects_.bloom;
        settings_.outline = outline_;
        saveSettings();
    }
    if (actions.toggleShadowCaching) {
        shadowCaching_ = !shadowCaching_;
        renderer_.setShadowCaching(shadowCaching_);
        nextExposureTitleUpdate_ = 0.0;
    }
    if (actions.toggleExposure) {
        showExposure_ = !showExposure_;
        nextExposureTitleUpdate_ = 0.0;
        if (!showExposure_) {
            updateExposureTitle(0.0);
        }
    }
    if (!playingV2() && actions.toggleWallLamp) {
        wallLamp_ = !wallLamp_;
        renderer_.setWallLamp(wallLamp_);
    }
    if (actions.toggleMasks || actions.toggleReflections) {
        masks_ ^= actions.toggleMasks;
        reflections_ ^= actions.toggleReflections;
        renderer_.setGalleryComparison(masks_, reflections_);
    }
    if (actions.toggleNormalMaps || actions.toggleRoughnessOverride) {
        normalMaps_ ^= actions.toggleNormalMaps;
        roughnessOverride_ ^= actions.toggleRoughnessOverride;
        renderer_.setMaterialComparison(normalMaps_, roughnessOverride_);
        nextExposureTitleUpdate_ = 0.0;
    }
    const float sensitivity = settings_.sensitivity*.01f;
    camera_.orbit(actions.lookX*sensitivity, actions.lookY*sensitivity);

    accumulator_ += resetScenePending_ ? fixedStep : std::min(elapsed, maxFrameTime);
    // Allow for roundoff when frame intervals add up to an exact simulation step.
    while (accumulator_ + 1e-9 >= fixedStep) {
        if (resetScenePending_ || switchLevelPending_) {
            std::string next = levelName_;
#ifdef UMBRA_TEST_BUILD
            if (switchLevelPending_) {
                if (mode_ == RunMode::Interactive || mode_ == RunMode::Milestone13Test ||
                    mode_ == RunMode::Milestone14Test || mode_ == RunMode::Milestone15Test ||
                    mode_ == RunMode::Milestone17Test || mode_ == RunMode::Milestone18Test || mode_ == RunMode::Milestone19Test) {
                    next = levelName_ == "museum" || playingV2() ? "courtyard" :
                           levelName_ == "courtyard" ? "exhibition" : museumV2_ ? "museum-v2-play" : "museum";
                } else {
                    next = levelName_ == "exhibition" ? "courtyard" : "exhibition";
                }
            }
#endif
            resetScenePending_ = false;
            switchLevelPending_ = false;
            try {
                world_.reload(readLevel(next));
#ifdef UMBRA_TEST_BUILD
                const bool wasV2 = playingV2();
                levelName_ = next;
                if (graybox_ || playingV2()) buildGrayboxRegions();
                if (museumV2_) {
                    renderer_.setMuseumArt(!playingV2());
                    renderer_.setWallLamp(playingV2() || wallLamp_);
                    if (wasV2 != playingV2()) {
                        postEffects_.bloom = playingV2();
                        renderer_.setPostEffects(postEffects_);
                    }
                }
#else
                buildGrayboxRegions();
#endif
            } catch (const std::exception& error) {
                if (mode_ != RunMode::Interactive) {
                    throw;
                }
                std::fprintf(stderr, "%s\n", error.what());
                accumulator_ = 0.0;
                break;
            }
            playerExposure_ = {};
            if (returnHome) {
                titleMenu_.open(TitleMenu::Page::Home);
                session_ = GameSession(true);
                showDebug_ = false;
                camera_ = {};
            } else {
                session_.restart();
            }
            nextExposureTitleUpdate_ = 0.0;
            resetPlayer();
            accumulator_ = 0.0;
            moveCratePending_ = false;
            interactPending_ = false;
            decoyPending_ = false;
            noises_ = {};
            particles_ = {};
            grab_ = {};
            if (!showExposure_) {
                updateExposureTitle(0.0);
            }
            toggleLightPending_ = false;
            fixedCamera_ = false;
            showShadowDepth_ = false;
            break;
        }
        const auto gestureAt = [&](Gesture action, ObjectId id) {
            if (!playingV2()) return;
            const Vec3 from = player_.position();
            const auto target = world_.transform(id);
            const Vec3 to = target.center;
            playerMotion_.trigger(action,{to.x-from.x,0,to.z-from.z},
                                  {to.x,to.y+target.halfSize.y+.37f,to.z});
        };
        if (interactPending_) {
            if (const auto action = interaction()) {
                switch (action->kind) {
                case ActionKind::Shutdown: {
                    const auto& device = world_.definition().switches[action->deviceIndex];
                    monitorFor(device).suspend(device.seconds);
                    audio_.play(Cue::Shutdown);
                    gestureAt(Gesture::Press,action->id);
                    break;
                }
                case ActionKind::Lift:
                    audio_.play(Cue::Lift);
                    gestureAt(Gesture::Press,action->id);
                    caseOpen_ = true;
                    caseLiftStartY_ = world_.transform(ObjectId::DisplayGlass).center.y;
                    caseLiftProgress_ = 0.0f;
                    break;
                case ActionKind::Collect:
                    gestureAt(Gesture::Collect,action->id);
                    audio_.play(Cue::Pickup);
                    session_.collect();
                    collectedAt_ = session_.elapsed();
                    break;
                case ActionKind::Grab:
                case ActionKind::Release:
                    grab_.toggle(world_, collision_, player_.position());
                    break;
                }
                lastInteraction_ = action;
                actionTime_ = session_.elapsed();
            }
            interactPending_ = false;
            nextExposureTitleUpdate_ = 0.0;
            if (!showExposure_) {
                updateExposureTitle(0.0);
            }
        }
        if (caseLiftProgress_ < 1.0f) {
            constexpr float liftSeconds = 1.2f;
            caseLiftProgress_ = std::min(1.0f, caseLiftProgress_ + static_cast<float>(fixedStep) / liftSeconds);
            const float t = caseLiftProgress_;
            auto glass = world_.transform(ObjectId::DisplayGlass);
            glass.center.y = caseLiftStartY_ + 2.2f * t * t * (3.0f - 2.0f * t);
            world_.setTransform(ObjectId::DisplayGlass, glass);
        }
#ifdef UMBRA_TEST_BUILD
        if (moveCratePending_ && !grab_.held()) {
            Transform crate = world_.transform(ObjectId::Crate);
            crate.center.x = -crate.center.x;
            world_.setTransform(ObjectId::Crate, crate);
            if (collision_.overlaps(player_.capsule())) {
                crate.center.x = -crate.center.x;
                world_.setTransform(ObjectId::Crate, crate);
            }
        }
        moveCratePending_ = false;
        if (toggleLightPending_) {
            world_.toggleLight();
            playerExposure_ = {};
            toggleLightPending_ = false;
        }
#endif
        const Vec3 heading = fixedCamera_ ? Vec3{0.0f, 0.0f, -1.0f} : camera_.horizontalForward();
        const Vec3 direction = guardView_ ? Vec3{} : Vec3{
            heading.x * actions.forward - heading.z * actions.strafe,
            0.0f,
            heading.z * actions.forward + heading.x * actions.strafe
        };
        const Vec3 before = player_.position();
        if (decoyPending_ && !grab_.held()) {
            if (playingV2() && !noises_.flying()) playerMotion_.trigger(Gesture::Throw,heading);
            noises_.throwDecoy(before, heading, aimedLamp());
        }
        decoyPending_ = false;
        if (grab_.held()) {
            const ObjectId held = *grab_.held();
            const float oldX = world_.transform(held).center.x;
            grab_.move(world_, collision_, player_, std::clamp(direction.x, -1.0f, 1.0f),
                       static_cast<float>(fixedStep));
            if (playingV2() && settings_.environment.dragDust && held!=ObjectId::LampStand) {
                const auto& box = world_.transform(held);
                particles_.drag(box,box.center.x-oldX);
            }
        } else {
            player_.step(direction, actions.sprint, actions.crouch, static_cast<float>(fixedStep), collision_);
        }
        particles_.step(static_cast<float>(fixedStep), collision_);
        const auto impact = noises_.stepDecoy(static_cast<float>(fixedStep), collision_);
        const auto footstep = noises_.footsteps(before, player_.position(), actions.sprint && !grab_.held(),
                                                player_.crouching());
        const StepSounds sounds{impact ? std::optional<SoundEvent>{impact->sound} : std::nullopt, footstep};
        if (!playingV2() && footstep && actions.sprint && !player_.crouching() && !grab_.held())
            particles_.footstep(footstep->position);
        const auto after = player_.position();
        if (world_.updateRegion(after)) playerExposure_ = {};
        if (playingV2()) {
            const Vec3 delta{after.x-before.x,0,after.z-before.z};
            const bool quiet = grab_.held() || std::hypot(delta.x,delta.z) < 2*fixedStep ||
                std::any_of(guards_.begin(),guards_.end(),[&](const GuardAI& g) {
                    return std::hypot(after.x-g.position().x,after.z-g.position().z)<4.f;
                });
            MotionInput input{after,delta,player_.yaw(),player_.crouching(),quiet};
            Transform box;
            if (grab_.held()) {
                box = world_.transform(*grab_.held());
                input.box = &box;
            }
            if (auto foot = playerMotion_.animate(input,float(fixedStep))) {
                particles_.footstep(*foot);
                audio_.play(Cue::Step,player_.crouching() ? .12f : actions.sprint ? .65f : .32f);
            }
        } else {
            playerMotion_.step(std::hypot(after.x-before.x,after.z-before.z),player_.crouching(),float(fixedStep));
        }
        if (impact) {
            const bool broken = world_.breakLight(impact->object);
            particles_.impact(impact->sound.position);
            if (broken) {
                particles_.shatter(impact->contact);
                if (playingV2() && settings_.environment.moths && settings_.environment.scatter)
                    particles_.startle(impact->object);
                playerExposure_ = {};
            }
            audio_.play(broken ? Cue::Glass : Cue::Bell);
        }
        updateGuards(sounds);
        if (playingV2()) {
            const auto region = world_.region();
            hud_.step(float(fixedStep), region ? std::string_view(region->name) : std::string_view{},
                      caseOpen_, caseLiftProgress_ < 1, session_.carrying(), guards_, monitors_);
        }
        accumulator_ = std::max(0.0, accumulator_ - fixedStep);
        if (!session_.playing()) {
            audio_.play(session_.state()==SessionState::Escaped ? Cue::Escape : Cue::Caught);
            if (playingV2() && session_.state() == SessionState::Escaped && settings_.environment.departure)
                sequence_.startDeparture(currentView(playerTransform()), collision_);
            nextExposureTitleUpdate_ = 0;
            accumulator_ = 0.0;
            break;
        }
    }
}

Transform Application::playerTransform() const {
    const Vec3 feet = player_.position();
    const float halfHeight = player_.capsule().height / 2.0f;
    return {{feet.x, feet.y + halfHeight, feet.z}, {0.26f, halfHeight, 0.22f}, player_.yaw()};
}

void Application::updateGuards(const StepSounds& sounds) {
    const auto player = playerTransform();
    float exposure = playerExposure_.selected().total();
    if (!playerExposure_.usesGpu()) {
        exposure = sampleCpuExposure(activeLights(), collision_, player).total();
    }
    int newAlerts = 0;
    std::optional<DetectionSource> detectedBy;
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        auto& guard = guards_[i];
        const Vec3 before = guard.position();
        const float previousAlert = guard.alert();
        if (playingV2()) {
            auto foot = guard.stepStyled(guardMotions_[i], float(fixedStep), player, exposure, collision_, holdPatrol_, sounds);
            if (foot) {
                particles_.footstep(*foot);
                float volume = GameAudio::attenuation(player.center,guard.position(),9);
                if (volume>0 && collision_.castSegment(player.center,guard.eye(),CollisionMask::Sight))
                    volume *= .2f;
                audio_.play(Cue::Boot,volume);
            }
        } else {
            guard.step(float(fixedStep), player, exposure, collision_, holdPatrol_, sounds);
            const Vec3 after = guard.position();
            guardMotions_[i].step(std::hypot(after.x-before.x,after.z-before.z),false,float(fixedStep));
        }
        newAlerts += previousAlert < 0.60f && guard.alert() >= 0.60f;
        if (guard.detected() && !detectedBy) {
            detectedBy = DetectionSource{DetectionKind::Guard, guard.id()};
        }
    }
    for (auto& monitor : monitors_) {
        const float previousAlert = monitor.alert();
        const auto region = world_.region();
        const auto id = monitor.definition().id;
        const bool local = !region || std::find(region->monitors.begin(),region->monitors.end(),id)!=region->monitors.end();
        const float before = monitor.remaining();
        monitor.step(static_cast<float>(fixedStep),player,collision_,local);
        if (local && before>1 && monitor.remaining()<=1) audio_.play(Cue::Warning);
        if (local && before>0 && monitor.active()) audio_.play(Cue::Online);
        newAlerts += previousAlert < 0.60f && monitor.alert() >= 0.60f;
        if (monitor.alert() >= 1.0f && !detectedBy) {
            detectedBy = DetectionSource{DetectionKind::Monitor, monitor.definition().id};
        }
    }
    if (usesSession()) {
        session_.step(fixedStep, player.center, world_.definition().exit, newAlerts, detectedBy);
        if (playingV2() && detectedBy) {
            Vec3 source = player.center;
            for (const auto& g : guards_) if (g.id()==detectedBy->id) source = g.position();
            for (const auto& m : monitors_) if (m.definition().id==detectedBy->id) source = m.definition().position;
            playerMotion_.trigger(Gesture::Shock,{source.x-player.center.x,0,source.z-player.center.z});
        }
    }
}

void Application::addFlashlights(SceneLights& lights) const {
    int layer = 2;
    for (std::size_t i = 0; i < guards_.size(); ++i) {
        if (auto light = guards_[i].flashlight(guardMotions_[i].pose())) {
            lights[layer++] = *light;
        }
    }
}

void Application::addMonitorLights(SceneLights& lights) const {
    for (std::size_t i = 0; i < monitors_.size(); ++i) {
        lights[maxExposureLights + i] = monitors_[i].projection();
    }
}

SceneLights Application::activeLights() const {
    return activeLights(world_.region(), player_.position());
}

SceneLights Application::activeLights(const LevelRegion* region, Vec3 feet) const {
    if (!region) {
        auto lights = world_.lights();
        addFlashlights(lights);
        addMonitorLights(lights);
        return lights;
    }
    const auto& level = world_.definition();
    SceneLights lights{};
    for (std::size_t slot = 0; slot < region->lights.size(); ++slot) {
        const auto id = region->lights[slot];
        if (id == level.light.id) {
            lights[slot] = world_.light();
        } else if (level.moon && id == level.moon->id) {
            auto moon = *level.moon;
            const auto& bounds = region->moonBounds ? *region->moonBounds : region->bounds.front();
            moon.position = bounds.center;
            moon.range = std::max(30.0f, 2 * std::hypot(bounds.halfSize.x, bounds.halfSize.z) + 12.0f);
            lights[slot] = moon;
        } else {
            for (const auto& fixed : world_.regionalLights()) {
                if (fixed.id != id) continue;
                lights[slot] = fixed;
                if (fixed.wallLamp) {
                    // Fade the shared output before returning the slot at a doorway
                    // or west-gallery boundary. Never fade against a solid wall.
                    float distance = .55f;
                    for (const auto& other : level.regions) {
                        if (&other == region || (!other.transition && region->name.rfind("G-West-",0) != 0))
                            continue;
                        if (!other.transition && other.name != "G" && other.name.rfind("G-West-",0) != 0)
                            continue;
                        for (const auto& b : other.bounds) {
                            const float dx = std::max(0.f, std::abs(feet.x-b.center.x)-b.halfSize.x);
                            const float dz = std::max(0.f, std::abs(feet.z-b.center.z)-b.halfSize.z);
                            distance = std::min(distance, std::max(dx,dz));
                        }
                    }
                    const float t = distance / .55f;
                    lights[slot].intensity *= t*t*(3-2*t);
                }
                break;
            }
            for (std::size_t i = 0; i < guards_.size(); ++i) {
                if (guards_[i].id() == id) lights[slot] = *guards_[i].flashlight(guardMotions_[i].pose());
            }
        }
    }
    for (std::size_t slot = 0; slot < region->monitors.size(); ++slot) {
        for (const auto& monitor : monitors_) {
            if (monitor.definition().id == region->monitors[slot]) lights[maxExposureLights + slot] = monitor.projection();
        }
    }
    return lights;
}

bool Application::usesSession() const {
#ifdef UMBRA_TEST_BUILD
    if (graybox_) return false;
    if (playingV2()) return true;
    return mode_ == RunMode::Interactive || mode_ == RunMode::Milestone12Test ||
           mode_ == RunMode::Milestone13Test || mode_ == RunMode::Milestone14Test ||
           mode_ == RunMode::Milestone15Test || mode_ == RunMode::Milestone17Test ||
           mode_ == RunMode::Milestone18Test || mode_ == RunMode::Milestone19Test;
#else
    return true;
#endif
}

std::optional<std::size_t> Application::switchTarget() const {
    const Vec3 hand = playerTransform().center;
    const auto& switches = world_.definition().switches;
    float nearest = 1.40f;
    std::optional<std::size_t> result;
    for (std::size_t i = 0; i < switches.size(); ++i) {
        const auto position = world_.transform(switches[i].entity).center;
        const float distance = std::hypot(hand.x - position.x, hand.y - position.y, hand.z - position.z);
        if (distance <= nearest) {
            const auto hit = collision_.castSegment(hand, position, CollisionMask::Sight);
            if (!hit || hit->object == switches[i].entity) {
                nearest = distance;
                result = i;
            }
        }
    }
    return result;
}

const Monitor& Application::monitorFor(const MonitorSwitch& device) const {
    return *std::find_if(monitors_.begin(), monitors_.end(), [&](const Monitor& monitor) {
        return monitor.definition().id == device.monitor;
    });
}

Monitor& Application::monitorFor(const MonitorSwitch& device) {
    return *std::find_if(monitors_.begin(), monitors_.end(), [&](const Monitor& monitor) {
        return monitor.definition().id == device.monitor;
    });
}

bool Application::caseSwitchInReach() const {
    const auto device = world_.definition().caseSwitch;
    if (!device) return false;
    const Vec3 hand = playerTransform().center;
    const Vec3 target = world_.transform(*device).center;
    return std::hypot(target.x-hand.x, target.y-hand.y, target.z-hand.z) <= 1.4f &&
           !collision_.castSegment(hand, target, CollisionMask::Solid, 0, *device);
}

std::optional<Application::Interaction> Application::interaction() const {
    if (const auto held = grab_.held()) return Interaction{ActionKind::Release,*held};
    if (const auto index = switchTarget()) {
        const auto& device = world_.definition().switches[*index];
        if (!monitorFor(device).active()) return {};
        return Interaction{ActionKind::Shutdown,device.entity,*index};
    }
    if (!caseOpen_ && caseSwitchInReach()) return Interaction{ActionKind::Lift,*world_.definition().caseSwitch};
    if (canCollectExhibit()) return Interaction{ActionKind::Collect,world_.definition().objective};
    if (const auto id = grab_.target(world_,collision_,player_.position())) return Interaction{ActionKind::Grab,*id};
    return {};
}

bool Application::canCollectExhibit() const {
    if (!caseOpen_ || caseLiftProgress_ < 1.0f) return false;
    return !session_.carrying() && usesSession() && exhibitInReach();
}

bool Application::exhibitInReach() const {
    const ObjectId exhibit = world_.definition().objective;
    const Vec3 target = world_.transform(exhibit).center;
    const Vec3 player = playerTransform().center;
    if (std::hypot(target.x - player.x, target.y - player.y, target.z - player.z) > 1.6f) {
        return false;
    }
    const auto hit = collision_.castSegment(player, target, CollisionMask::Sight);
    return !hit || hit->object == exhibit;
}

SceneOverlay Application::sceneOverlay(const SceneSnapshot& scene, const Transform& player) const {
    SceneOverlay overlay;
    overlay.frameDisplayCover = playingV2();
    if (playingV2() && (session_.playing() || session_.state() == SessionState::Failed))
        overlay.danger = hud_.feedback(settings_);
    overlay.presentation = sequence_.active();
    overlay.waterTime = static_cast<float>(session_.elapsed()) + sequence_.ambientOffset();
    overlay.particles = &particles_.active();
    if (playingV2()) {
        overlay.environmentLights = &world_.regionalLights();
        overlay.environmentEvents = &particles_;
        if (caseOpen_ && settings_.environment.exhibitGlow) {
            const auto& stand = world_.transform(world_.definition().objective);
            const double age = session_.elapsed()-collectedAt_;
            if (!session_.carrying() || (collectedAt_>=0 && age<.42)) {
                overlay.exhibitCenter = Vec3{stand.center.x,stand.center.y+stand.halfSize.y+.37f,stand.center.z};
                overlay.glowPhase = session_.carrying() ? 1.f+float(age/.42) : caseLiftProgress_;
            }
        }
        overlay.environment = settings_.environment;
    }
    overlay.playerPose = playerMotion_.pose();
    for (const auto& motion : guardMotions_) overlay.guardPoses.push_back(motion.pose());
    const auto line = [&](Vec3 a, Vec3 b, float thickness) {
        const float dx = b.x - a.x;
        const float dz = b.z - a.z;
        overlay.markers.push_back({{(a.x + b.x) * 0.5f, a.y, (a.z + b.z) * 0.5f},
                                   {thickness, thickness, std::hypot(dx, dz) * 0.5f},
                                   std::atan2(dx, dz)});
    };
    for (const auto& monitor : monitors_) {
        const auto* region = world_.region();
        if (!region || std::find(region->monitors.begin(), region->monitors.end(), monitor.definition().id) != region->monitors.end())
            overlay.monitorEmitters.push_back(monitor.projection());
        if (showDebug_) {
            const auto& device = monitor.definition();
            const auto locations = monitor.samplePoints(player);
            for (std::size_t i = 0; i < locations.size(); ++i) {
                if (monitor.points()[i] == ScanPoint::Outside) {
                    continue;
                }
                auto point = locations[i];
                const float dx = device.position.x - point.x;
                const float dz = device.position.z - point.z;
                const float scale = 0.34f / std::max(0.34f, std::hypot(dx, dz));
                point.x += dx * scale;
                point.z += dz * scale;
                auto& markers = monitor.points()[i] == ScanPoint::Visible ? overlay.exposedPoints : overlay.blockedPoints;
                markers.push_back({point, {0.07f, 0.07f, 0.07f}});
            }
        }
    }
    if (guardView_) {
        overlay.viewingGuard = guards_[*guardView_].id();
    }
    if (!playingV2() && usesSession() && session_.playing() && !guardView_) {
        const auto held = grab_.held();
        const auto target = held ? held : grab_.target(world_, collision_, player_.position());
        if (target) {
            const Transform body = world_.transform(*target);
            const Vec3 p{body.center.x, 0.035f, body.center.z + body.halfSize.z + 0.12f};
            if (held) {
                const Vec3 a{p.x - 0.90f, p.y, p.z};
                const Vec3 b{p.x + 0.90f, p.y, p.z};
                line(a, b, 0.025f);
                for (const float z : {-0.19f, 0.19f}) {
                    line(a, {a.x + 0.22f, p.y, p.z + z}, 0.025f);
                    line(b, {b.x - 0.22f, p.y, p.z + z}, 0.025f);
                }
            } else if (!canCollectExhibit()) {
                overlay.markers.push_back({p, {0.22f, 0.035f, 0.08f}});
            }
        }
    }
    if (showDebug_) {
        const auto lamp = scene.lights[scene.primarySlot()].position;
        overlay.markers.push_back({{lamp.x, lamp.y + 0.35f, lamp.z}, {0.12f, 0.12f, 0.12f}, 0.785f});
        for (Vec3 point : playerProbePoints(player, scene.lights[0].position)) {
            overlay.markers.push_back({point, {0.07f, 0.07f, 0.07f}});
        }
        const float range = GuardAI::visionRange(playerExposure_.selected().total());
        for (const auto& guard : guards_) {
            if (guard.id() == overlay.viewingGuard) {
                continue;
            }
            const Vec3 eye = guard.eye();
            const auto edge = [&](float offset) {
                return Vec3{eye.x + range * std::sin(guard.yaw() + offset), eye.y,
                            eye.z + range * std::cos(guard.yaw() + offset)};
            };
            constexpr int slices = 10;
            constexpr float half = GuardAI::visionHalfAngle;
            line(eye, edge(-half), 0.015f);
            line(eye, edge(half), 0.015f);
            for (int i = 0; i < slices; ++i) {
                line(edge(-half + 2.0f * half * i / slices),
                     edge(-half + 2.0f * half * (i + 1) / slices), 0.015f);
            }
        }
    }
    return overlay;
}

std::optional<Vec3> Application::assistedLamp(const CameraView& view, ObjectId* fixture) const {
    if (grab_.held() || noises_.flying()) return {};
    const auto feet = player_.position();
    const auto heading = camera_.horizontalForward();
    for (const auto& lamp : world_.regionalLights()) {
        if (!lamp.breakableFixture || !lamp.enabled || lamp.broken) continue;
        const auto id = *lamp.breakableFixture;
        const auto target = world_.transform(id).center;
        const float dx = target.x-feet.x, dz = target.z-feet.z;
        if (std::hypot(dx,target.y-feet.y-.75f,dz)>lampReach) continue;
        // A trailing camera can see targets behind the player. Only assist forward throws.
        if (dx*heading.x+dz*heading.z < .92f*std::hypot(dx,dz)) continue;
        int width, height;
        glfwGetFramebufferSize(window_.handle(),&width,&height);
        if (width<=0 || height<=0) return {};
        const auto screen = view.project(target,float(width),float(height));
        if (screen.z<CameraView::nearPlane || std::abs(screen.x-width*.5f)>width*.13f ||
            screen.y<height*.045f || screen.y>height*.45f) continue;
        if (collision_.castSegment(view.eye,target,CollisionMask::Sight,0,id,true)) continue;

        // Simulate a private bell with exactly the same launch and swept collisions as Q.
        NoiseActions preview;
        preview.throwDecoy(feet,heading,target);
        while (preview.flying()) {
            const auto hit = preview.stepDecoy(float(fixedStep),collision_);
            if (!hit) continue;
            if (hit->object != id) break;
            if (fixture) *fixture = id;
            return target;
        }
    }
    return {};
}

std::optional<Vec3> Application::aimedLamp(ObjectId* fixture) const {
    if (fixedCamera_ || guardView_) return std::nullopt;
    const auto view = currentView(playerTransform());
    if (playingV2() && !camera_.firstPerson()) return assistedLamp(view,fixture);
    const Vec3 end{view.eye.x + 13.0f * view.forward.x, view.eye.y + 13.0f * view.forward.y,
                   view.eye.z + 13.0f * view.forward.z};
    const auto hit = collision_.castSegment(view.eye, end, CollisionMask::Solid);
    if (!hit) return std::nullopt;
    const auto target = world_.breakableLampTarget(hit->object);
    const auto feet = player_.position();
    if (!target || std::hypot(target->x - feet.x, target->y - feet.y - 0.75f, target->z - feet.z) > lampReach)
        return std::nullopt;
    if (fixture) *fixture = hit->object;
    return target;
}

CameraView Application::currentView(const Transform& player) const {
    if (guardView_) {
        const auto& guard = guards_[*guardView_];
        const float sinYaw = std::sin(guard.yaw());
        const float cosYaw = std::cos(guard.yaw());
        return {guard.eye(), {-cosYaw, 0.0f, sinYaw}, {0.0f, 1.0f, 0.0f}, {sinYaw, 0.0f, cosYaw}};
    }
    if (!fixedCamera_) {
        if (camera_.firstPerson()) {
            return camera_.eyeView({player.center.x, player.center.y + player.halfSize.y - 0.10f,
                                    player.center.z});
        }
        return camera_.view({player.center.x, player.center.y + 0.10f, player.center.z}, collision_);
    }
    CameraView view = fixedSceneView;
    if (graybox_ || playingV2()) {
        view.eye = {player.center.x, 24.0f, player.center.z};
        return view;
    }
    if (levelName_ == "museum") {
        view.eye.x = std::clamp(player.center.x - 5.0f, 0.0f, 11.0f);
    }
    if (!monitors_.empty() && player.center.z < -7.4f) {
        view.eye.z = -8.7f;
    } else if (levelName_ == "museum" && player.center.z > 1.5f) {
        view.eye.z = std::max(-2.0f, player.center.z - 2.5f);
    }
    return view;
}

void Application::drawTitleScene(int width, int height) {
    const float t = titleMenu_.time();
    const float push = titleMenu_.push();
    const Vec3 eye{3.45f+.12f*std::sin(t*.3f)+.46f*push, 1.44f, -18.65f+.15f*std::cos(t*.23f)+1.32f*push};
    const float x = std::sin(1.415f), z = -std::cos(1.415f);
    const float up = std::sin(.10f-.05f*push), flat = std::cos(.10f-.05f*push);
    const CameraView view{eye, {-z,0,x}, {-x*up,flat,-z*up}, {x*flat,up,z*flat}};
    constexpr auto feet = TitleMenu::feet;
    auto scene = world_.snapshot();
    // Keep presentation shadows and probes separate from the initial gameplay frame.
    scene.generation |= 1ull << 63;
    const auto region = world_.regionAt(feet);
    if (region) scene.look = region->look;
    scene.lights = activeLights(region, feet);
    // Keep the entrance lighting but remove beams belonging to the gameplay patrols.
    auto beam = titleMenu_.guards().front().flashlight(titleMenu_.guardPose());
    for (auto& light : scene.lights) {
        if (!light.handheld) continue;
        light = beam.value_or(SceneLight{});
        beam.reset();
    }
    const Transform hero{{feet.x,.7f,feet.z},{.25f,.70f,.22f},TitleMenu::yaw};
    SceneOverlay overlay;
    overlay.presentation = true;
    overlay.waterTime = t;
    overlay.environmentLights = &world_.regionalLights();
    overlay.environment = settings_.environment;
    overlay.playerPose = titleMenu_.playerPose();
    overlay.guardPoses.push_back(titleMenu_.guardPose());
    const auto boxes = grayboxCameraBoxes(scene.boxes, view, static_cast<float>(width)/height);
    renderer_.drawLitScene(width, height, view, scene, hero, false, titleMenu_.guards(),
                           {}, {}, {}, overlay, &boxes);
}

void Application::drawScreen(int width, int height) {
    if (sequence_.active() && session_.state() != SessionState::Paused) {
        drawFrame(width, height);
        const float h = std::max(1080.f, 810.f*height/width);
        const float w = h*width/height;
        canvas_.begin(w,h);
        canvas_.box(w-244,h-104,202,66,22,0x10172e,.89f);
        canvas_.box(w-231,h-94,91,39,10,0xfff1ce);
        canvas_.text(L"Enter",w-186,h-66,23,0x10172e,0,true);
        canvas_.text(menuText::skip,w-100,h-65,26,0xfff1ce,2,true);
        canvas_.box(w-225,h-50,164*sequence_.progress(),5,2,0xffc857);
        canvas_.flush();
        return;
    }
    if (playingV2() && !session_.playing()) {
        if (session_.finished()) titleMenu_.showResult();
        if (session_.state() == SessionState::Title) drawTitleScene(width, height);
        else drawFrame(width, height);
        titleMenu_.draw(canvas_, renderer_, width, height, settings_, session_);
        return;
    }
    drawFrame(width, height);
    drawSessionPanel(width, height);
    drawDebugPanel(width, height);
}

void Application::drawFrame(int width, int height, bool useLighting) {
    const Transform player = playerTransform();
    const auto view = sequence_.view(currentView(player));
    SceneSnapshot scene = world_.snapshot();
    if (useLighting) {
        scene.lights = activeLights();
        if (!sequence_.active()) playerExposure_.update(scene, player, renderer_.pollLightProbes(scene));
        const bool showObjectives = usesSession();
        const auto exhibit = showObjectives && !session_.carrying()
            ? std::optional<Transform>{world_.transform(world_.definition().objective)} : std::nullopt;
        const auto exit = showObjectives ? std::optional<Transform>{world_.definition().exit} : std::nullopt;
        const bool cull = (graybox_ || playingV2()) && cullGraybox_;
        const auto cameraBoxes = cull ? grayboxCameraBoxes(scene.boxes, view, static_cast<float>(width) / height) : SceneBoxes{};
        renderer_.drawLitScene(width, height, view, scene, player, showShadowDepth_, guards_,
                               noises_.decoyPose(), exhibit, exit, sceneOverlay(scene, player), cull ? &cameraBoxes : nullptr);
        return;
    }
    renderer_.beginFrame(width, height, view);
    renderer_.drawOpaqueScene(scene);
    if (!view.hidePlayer) renderer_.drawBox(player.center, player.halfSize, player.yaw);
}

void Application::addInteractionPrompt() {
    using Icon = WorldHud::Icon;
    const auto action = interaction();
    const double elapsed = session_.elapsed()-actionTime_;
    if (lastInteraction_) {
        const auto& last = *lastInteraction_;
        bool nearby = action && action->id == last.id;
        if (!action) {
            if (last.kind==ActionKind::Shutdown) nearby = switchTarget()==last.deviceIndex;
            if (last.kind==ActionKind::Lift) nearby = caseSwitchInReach();
            if (last.kind==ActionKind::Collect) nearby = exhibitInReach();
        }
        if (!nearby || elapsed>=.34) lastInteraction_.reset();
    }

    const bool press = lastInteraction_ && elapsed<.1;
    const bool lifting = caseOpen_ && caseLiftProgress_<1 && caseSwitchInReach();
    if (!action && !lastInteraction_ && !lifting) return;
    const auto id = lifting ? *world_.definition().caseSwitch :
                    lastInteraction_ ? lastInteraction_->id : action->id;
    const auto body = world_.transform(id);
    auto anchor = body.center;
    anchor.y += std::min(.62f,body.halfSize.y);
    if (lifting && !press) {
        worldHud_.prompt(collision_,anchor,id,Icon::Lift,{},caseLiftProgress_,false);
    } else if (lastInteraction_ && !press) {
        worldHud_.prompt(collision_,anchor,id,Icon::Done,{},1,false);
    } else {
        const auto kind = press ? lastInteraction_->kind : action->kind;
        std::wstring_view label;
        switch (kind) {
        case ActionKind::Shutdown: label = menuText::hud[3]; break;
        case ActionKind::Lift: label = menuText::actions[1]; break;
        case ActionKind::Collect: label = menuText::actions[2]; break;
        case ActionKind::Grab: label = menuText::actions[0]; break;
        case ActionKind::Release: label = menuText::hud[1]; break;
        }
        worldHud_.prompt(collision_,anchor,id,Icon::Use,label,press ? 1.f : 0.f,kind==ActionKind::Release);
    }
}

void Application::drawGameHud(int width, int height) {
    using Icon = WorldHud::Icon;
    const auto& labels = menuText::hud;
    ObjectId fixture{};
    const auto lamp = !grab_.held() && !guardView_ ? aimedLamp(&fixture) : std::nullopt;
    std::wstring hint;
    if (guardView_) hint = L"Tab  " + std::wstring(labels[8]);
    else if (const auto region = world_.region()) {
        if (region->name == "I" && player_.position().x > 4 && !grab_.held())
            hint = labels[11];
    }
    worldHud_.begin(width,height,settings_.hudScale,currentView(playerTransform()),hud_.feedback(settings_),
                    session_.elapsed(),showDebug_,!hint.empty());
    if (!guardView_) {
        addInteractionPrompt();
        if (lamp) {
            if (camera_.firstPerson())
                worldHud_.prompt(collision_,*lamp,fixture,Icon::Aim,menuText::actions[3],0,false);
            else
                worldHud_.lampLock(*lamp,menuText::actions[3]);
        } else if (!grab_.held() && !noises_.flying() && world_.region() && world_.region()->name.rfind("A",0)==0) {
            // A-L01 is a hint only. Throwing a bell never requires standing at this rail.
            constexpr auto railId = static_cast<ObjectId>(1243);
            const auto& boxes = world_.boxes();
            const auto rail = std::find_if(boxes.begin(),boxes.end(),
                [](const SceneBox& box) { return box.id==railId; });
            const auto feet = player_.position();
            if (rail!=boxes.end() && std::abs(feet.x-rail->transform.center.x)<rail->transform.halfSize.x &&
                std::abs(feet.z-rail->transform.center.z)<2.5f &&
                std::none_of(guards_.begin(),guards_.end(),[](const GuardAI& guard) {
                    return guard.id()==103 && guard.activity()!=GuardActivity::Patrol;
                })) {
                auto anchor = rail->transform.center;
                anchor.y += rail->transform.halfSize.y;
                worldHud_.prompt(collision_,anchor,railId,Icon::Aim,menuText::actions[4],0,false);
            }
        }
    }
    for (const auto& device : world_.definition().switches) {
        const auto& monitor = monitorFor(device);
        if (monitor.remaining()>0)
            worldHud_.timer(collision_,monitor.definition().position,monitor.remaining(),device.seconds);
    }
    for (const auto& guard : guards_) {
        if (guardView_ && guard.id()==guards_[*guardView_].id()) continue;
        const auto head = guard.eye();
        const auto activity = guard.activity();
        worldHud_.threat(collision_,guard.id(),head,guard.seesPlayer(),
                         activity==GuardActivity::Investigate || activity==GuardActivity::Search,guard.alert());
    }
    for (const auto& monitor : monitors_) {
        const auto& points = monitor.points();
        const bool watching = monitor.active() &&
            std::find(points.begin(),points.end(),ScanPoint::Visible)!=points.end();
        worldHud_.threat(collision_,monitor.definition().id,monitor.definition().position,
                         watching,false,monitor.alert(),true);
    }
    worldHud_.draw(canvas_);
    hud_.draw(canvas_,width,height,settings_.hudScale,playerExposure_.selected().total(),hint,showDebug_);
    if (camera_.firstPerson() && !guardView_ && !fixedCamera_ && !showShadowDepth_)
        panel_.drawReticle(width,height,lamp.has_value());
}

void Application::drawSessionPanel(int width, int height) {
    if (comparingWallLamps_) {
        panel_.draw(width, height, "Wall lamps off", "Comparison paused", "K  Restore and resume", PanelPosition::TopLeft);
        return;
    }
#ifdef UMBRA_TEST_BUILD
    if (graybox_ && session_.playing()) {
        panel_.draw(width, height, "Museum v2 graybox", "Follow the rooms to the west exit.",
                    graybox_->unlock ? "E  Grab  |  C  Overhead  |  R  Reset" : "C  Overhead  |  R  Reset  |  Esc  Pause",
                    PanelPosition::TopLeft);
        return;
    }
#endif
    char result[96];
    std::snprintf(result, sizeof(result), "Time %.1f s  |  Alerts %d", session_.elapsed(), session_.alerts());
    switch (session_.state()) {
    case SessionState::Title:
        panel_.draw(width, height, "UMBRA GAP", "Take the exhibit. Reach the exit.",
                    "Enter  Start     Esc or X  Quit", PanelPosition::Center);
        break;
    case SessionState::Paused:
        panel_.draw(width, height, "Paused", result, "Esc  Resume     R  Restart     X  Quit", PanelPosition::Center);
        break;
    case SessionState::Failed: {
        const auto detector = *session_.detectedBy();
        const std::string source = detector.kind == DetectionKind::Monitor ? "monitor " : "guard ";
        panel_.draw(width, height, "Detected", "Spotted by " + source + std::to_string(detector.id),
                    "Enter or R  Retry     X  Quit", playingV2() ? PanelPosition::TopLeft : PanelPosition::Center);
        break;
    }
    case SessionState::Escaped:
        panel_.draw(width, height, "Escaped with the exhibit", result, "Enter or R  Play again     X  Quit",
                    PanelPosition::Center);
        break;
    case SessionState::Playing: {
        if (playingV2()) {
            drawGameHud(width,height);
            return;
        }
        const Vec3 feet = player_.position();
        const bool workshop = levelName_ == "museum" && feet.x > 7.8f;
        const bool outsideHall = levelName_ == "museum" && (feet.z > 1.5f || workshop);
        const char* goal = !caseOpen_ ? "Unlock the display case in the workshop" : session_.missingExhibit() ? "You still need the exhibit" :
            session_.carrying() ? "Reach the exit" : outsideHall ? "Reach the exhibition" : "Take the exhibit";
        const auto held = grab_.held();
        const auto target = grab_.target(world_, collision_, feet);
        const auto device = switchTarget();
        float shutdown = 0.0f;
        for (const auto& monitor : monitors_) {
            shutdown = std::max(shutdown, monitor.remaining());
        }
        const bool lampTarget = !held && aimedLamp().has_value();
        std::string detail;
        if (guardView_) {
            detail = "Guard " + std::to_string(guards_[*guardView_].id()) + " view  |  Tab  Next view";
        } else if (held) {
            detail = "Move along the arrows  |  E  Release";
        } else if (lampTarget) {
            detail = "Q  Throw bell at the lamp";
        } else if (device && monitorFor(world_.definition().switches[*device]).active()) {
            detail = "E  Disable monitor";
        } else if (outsideHall && !workshop && shutdown > 0.0f) {
            detail = "Monitor offline  |  " + std::to_string(static_cast<int>(std::ceil(shutdown))) +
                     " s  |  Go through the next doorway";
        } else if (caseSwitchInReach()) {
            detail = caseOpen_ ? "Case open. Return to reception." : "E  Raise the exhibit glass cover";
        } else if (canCollectExhibit()) {
            detail = "E  Take exhibit";
        } else if (target) {
            detail = *target == ObjectId::LampStand ? "E  Grab lamp stand" :
                     *target == ObjectId::Crate ? "E  Grab crate" : "E  Grab cover crate";
        } else if (workshop) {
            detail = caseOpen_ ? "Return to reception through the staff entrance." :
                     "Case release: far end of the workshop, past the workbench.";
        } else if (outsideHall) {
            detail = feet.z > 6.8f ? "Enter the doorway between the pillars." :
                     (caseOpen_ ? "Use the switch. Q can draw the lookout away." : "Case release: through the right-hand staff door.");
        } else if (session_.carrying()) {
            detail = monitors_.empty() ? "Look for the exit markers on the floor." :
                     feet.z < -7.4f ? "Keep the crate between you and the monitor." :
                                      "Use the opening beyond the exhibit to reach the exit.";
        } else if (session_.missingExhibit()) {
            detail = "The exhibit is in the glass case.";
        } else {
            detail = "Use the crate or lamp to shade the marked lane.";
        }
        float alert = 0.0f;
        for (const auto& guard : guards_) {
            alert = std::max(alert, guard.alert());
        }
        const char* alertName = "Guard";
        for (const auto& monitor : monitors_) {
            if (monitor.alert() > alert) {
                alertName = "Monitor";
                alert = monitor.alert();
            }
        }
        const float exposure = playerExposure_.selected().total();
        char meters[96];
        std::snprintf(meters, sizeof(meters), "Light %.0f%%                    %s alert %.0f%%",
                      exposure * 100.0f, alertName, alert * 100.0f);
        panel_.draw(width, height, goal, detail, meters, PanelPosition::TopLeft, exposure, alert);
        if (camera_.firstPerson() && !guardView_ && !fixedCamera_ && !showShadowDepth_)
            panel_.drawReticle(width, height, lampTarget);
        break;
    }
    }
}

void Application::drawDebugPanel(int width, int height) {
    if (comparingWallLamps_ || !showDebug_ || !session_.playing()) {
        return;
    }
    const auto light = world_.light();
    const auto& exposure = playerExposure_.selected();
    const Vec3 player = player_.position();
    const Monitor* nearby = nullptr;
    float nearest = 5.0f;
    for (const auto& monitor : monitors_) {
        const auto position = monitor.definition().position;
        const float distance = std::hypot(player.x - position.x, player.z - position.z);
        if (distance < nearest) {
            nearest = distance;
            nearby = &monitor;
        }
    }
    char detail[96];
    char samples[96];
    if (nearby && !guardView_) {
        const auto& config = nearby->definition();
        const auto label = [](ScanPoint point) {
            switch (point) {
            case ScanPoint::Visible: return "seen";
            case ScanPoint::Blocked: return "blocked";
            case ScanPoint::Outside: return "outside";
            }
            return "";
        };
        std::snprintf(detail, sizeof(detail), "%s  |  Range %.1f m  |  Timer %.1f s",
                      nearby->active() ? "Scanning" : "Offline", config.range, nearby->remaining());
        const auto points = nearby->points();
        std::snprintf(samples, sizeof(samples), "Head %s  |  Torso %s  |  Feet %s",
                      label(points[0]), label(points[1]), label(points[2]));
        const std::string heading = "Monitor " + std::to_string(config.id) + "  |  Alert " +
                                    std::to_string(std::lround(nearby->alert() * 100.0f)) + "%";
        debugPanel_.draw(width, height, heading, detail, samples, PanelPosition::BottomRight);
        return;
    }
    std::snprintf(detail, sizeof(detail), "Lamp %s  (%.1f, %.1f, %.1f)  |  Guard range %.1f m",
                  light.enabled ? "on" : "off", light.position.x, light.position.y, light.position.z,
                  GuardAI::visionRange(exposure.total()));
    std::snprintf(samples, sizeof(samples), "%s  Head %.2f   Torso %.2f   Feet %.2f",
                  playerExposure_.usesGpu() ? "GPU" : "CPU", exposure.points[0], exposure.points[1], exposure.points[2]);
    std::string heading = "F1  Hide debug";
    if (!guards_.empty()) {
        const auto focused = guardView_ ? &guards_[*guardView_] :
            &*std::max_element(guards_.begin(), guards_.end(), [](const auto& a, const auto& b) {
                return a.alert() < b.alert();
            });
        heading = "Guard " + std::to_string(focused->id()) + "  |  Alert " +
                  std::to_string(std::lround(focused->alert() * 100.0f)) + "%";
    }
    debugPanel_.draw(width, height, heading, detail, samples, PanelPosition::BottomRight);
}

void Application::updateExposureTitle(double now) {
    const auto held = grab_.held();
    std::string baseTitle = "Umbra Gap | ";
#ifdef UMBRA_TEST_BUILD
    baseTitle += graybox_ ? "Museum v2 graybox" : playingV2() ? "Museum v2" : areaName(levelName_, player_.position());
#else
    baseTitle += "Museum";
#endif
    if (playingV2() && (!showDebug_ || !session_.playing())) {
        if (now == 0 || now >= nextExposureTitleUpdate_) {
            glfwSetWindowTitle(window_.handle(), baseTitle.c_str());
            nextExposureTitleUpdate_ = now + .2;
        }
        return;
    }
    if (held) {
        baseTitle += *held == ObjectId::LampStand ? " | Lamp held (E to release)" : " | Crate held (E to release)";
    }
    if (now < nextExposureTitleUpdate_) {
        return;
    }
    if (!guards_.empty()) {
        float alert = 0.0f;
        bool detected = session_.state() == SessionState::Failed;
        GuardActivity activity = GuardActivity::Patrol;
        for (const auto& guard : guards_) {
            alert = std::max(alert, guard.alert());
            detected = detected || guard.detected();
            if (guard.activity() != GuardActivity::Patrol) {
                activity = guard.activity();
            }
        }
        for (const auto& monitor : monitors_) {
            alert = std::max(alert, monitor.alert());
        }
        baseTitle += detected ? " | Detected" : " | Alert " + std::to_string(std::lround(100.0f * alert)) + "%";
        switch (activity) {
        case GuardActivity::Patrol: baseTitle += " | Patrol"; break;
        case GuardActivity::Investigate: baseTitle += " | Investigating"; break;
        case GuardActivity::Search: baseTitle += " | Searching"; break;
        case GuardActivity::Return: baseTitle += " | Returning"; break;
        }
    }
    if (holdPatrol_) {
        baseTitle += " | Patrol held (F5)";
    }
    if (camera_.firstPerson() && !fixedCamera_ && !guardView_) {
        baseTitle += " | First person (V)";
    }
    if (!volumetricLighting_ && mode_ == RunMode::Interactive) {
        baseTitle += " | Beam off (F7)";
    }
    if (!postEffects_.ambientOcclusion) baseTitle += " | SSAO off (F8)";
    if (!postEffects_.bloom) baseTitle += " | Bloom off (F9)";
    if (!postEffects_.toneMapping) baseTitle += " | Tone map off (F10)";
    if (!normalMaps_) baseTitle += " | Normal maps off (F11)";
    if (!masks_) baseTitle += " | Roughness mask off (M)";
    if (!reflections_) baseTitle += " | Reflection off (I)";
    if (roughnessOverride_) baseTitle += " | Roughness 0.72 (F12)";
    if (showDebug_) {
        const auto stats = renderer_.shadowStats();
        char shadows[96];
        std::snprintf(shadows, sizeof(shadows), " | Cache %s: %d redrawn %d reused | GPU %.3f ms",
                      shadowCaching_ ? "on" : "off", stats.updated, stats.reused,
                      renderer_.shadowGpuMilliseconds().value_or(0.0));
        baseTitle += shadows;
        if (playingV2()) {
            if (postEffects_.ambientOcclusion) {
                char ao[64];
                if (const auto ms = renderer_.occlusionGpuMilliseconds())
                    std::snprintf(ao, sizeof(ao), " | SSAO GPU %.3f ms (F8)", *ms);
                else std::snprintf(ao, sizeof(ao), " | SSAO GPU pending (F8)");
                baseTitle += ao;
            }
            char outline[62];
            if (!outline_) std::snprintf(outline, sizeof(outline), " | Outline off (O)");
            else if (const auto ms = renderer_.outlineGpuMilliseconds())
                std::snprintf(outline, sizeof(outline), " | Outline GPU %.3f ms (O)", *ms);
            else std::snprintf(outline, sizeof(outline), " | Outline GPU pending (O)");
            baseTitle += outline;
        }
    }
    if (!showExposure_) {
        glfwSetWindowTitle(window_.handle(), baseTitle.c_str());
        nextExposureTitleUpdate_ = now + 0.2;
        return;
    }

    char title[768];
    const auto& exposure = playerExposure_.selected();
    int written = std::snprintf(title, sizeof(title), "%s | %s %.3f (H %.2f T %.2f F %.2f)",
                                baseTitle.c_str(), playerExposure_.usesGpu() ? "GPU" : "CPU",
                                exposure.total(), exposure.points[0], exposure.points[1], exposure.points[2]);
    if (const auto& comparison = playerExposure_.comparison();
        comparison && written >= 0 && static_cast<std::size_t>(written) < sizeof(title)) {
        const auto& gpu = comparison->gpu;
        std::snprintf(title + written, sizeof(title) - static_cast<std::size_t>(written),
                      " | Matched GPU %.3f CPU %.3f | Frame %llu Scene %llu Delay %llu",
                      gpu.exposures.front().total(), comparison->cpu.total(),
                      static_cast<unsigned long long>(gpu.frame),
                      static_cast<unsigned long long>(gpu.generation),
                      static_cast<unsigned long long>(gpu.latencyFrames));
    }
    glfwSetWindowTitle(window_.handle(), title);
    nextExposureTitleUpdate_ = now + 0.2;
}

void Application::drawTestCube(int width, int height) const {
    const CameraView view{{0.0f, 0.0f, 3.2f}, {1.0f, 0.0f, 0.0f},
                          {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}};
    renderer_.beginFrame(width, height, view);
    renderer_.drawBox({}, {0.65f, 0.65f, 0.65f});
}

}

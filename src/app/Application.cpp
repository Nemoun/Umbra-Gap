#include "Application.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <windows.h>
#include <mmsystem.h>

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
constexpr double maxFrameTime = 0.25;
constexpr CameraView fixedSceneView{{0.0f, 10.0f, -2.0f}, {1.0f, 0.0f, 0.0f},
                                    {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};

const char* areaName(const std::string& level, Vec3 feet) {
    if (level == "museum") {
        if (feet.x > 7.8f) return feet.z < -7.8f ? "Loading overlook" : "Conservation workshop";
        if (feet.z < -7.8f) return "Loading bay";
        return feet.z > 6.8f ? "Courtyard" : feet.z > 1.5f ? "Reception" : "Exhibition";
    }
    return level == "courtyard" ? "Courtyard" : "Exhibition";
}

void saveFrame(const char* filename, int width, int height, const std::vector<unsigned char>& pixels) {
    BITMAPINFOHEADER info{};
    info.biSize = sizeof(info);
    info.biWidth = width;
    info.biHeight = height;
    info.biPlanes = 1;
    info.biBitCount = 32;
    BITMAPFILEHEADER header{};
    header.bfType = 0x4d42;
    header.bfOffBits = sizeof(header) + sizeof(info);
    header.bfSize = header.bfOffBits + static_cast<DWORD>(pixels.size());
    std::ofstream file(filename, std::ios::binary);
    file.write(reinterpret_cast<const char*>(&header), sizeof(header));
    file.write(reinterpret_cast<const char*>(&info), sizeof(info));
    if (!file.write(reinterpret_cast<const char*>(pixels.data()), pixels.size()))
        throw std::runtime_error("Cannot save comparison frame");
}

int readGreen(int x, int y) {
    std::array<unsigned char, 4> pixel{};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
    return pixel[1];
}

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

Application::Application(RunMode mode, std::optional<GrayboxOptions> graybox, bool museumV2)
    : mode_(mode), assetRoot_(assetDirectory()), graybox_(std::move(graybox)), museumV2_(museumV2),
      levelName_(graybox_ ? "museum-v2" : museumV2_ ? "museum-v2-play" : (mode == RunMode::Interactive || mode == RunMode::Milestone13Test ||
                  mode == RunMode::Milestone14Test || mode == RunMode::Milestone15Test ||
                  mode == RunMode::Milestone17Test || mode == RunMode::Milestone18Test ||
                  (mode == RunMode::Milestone19Test || mode == RunMode::Milestone20Test || mode == RunMode::Milestone22Test || mode == RunMode::Milestone23Test || mode == RunMode::Milestone24Test) ? "museum" : "exhibition")),
      window_(mode != RunMode::Interactive), renderer_(assetRoot_), session_(usesSession()),
      world_(readLevel(levelName_)) {
    resetPlayer();
    if (graybox_ || playingV2()) buildGrayboxRegions();
    const bool useArt = !graybox_ && !playingV2() && (mode == RunMode::Interactive || mode == RunMode::Milestone18Test ||
                        mode == RunMode::Milestone19Test || mode == RunMode::Milestone20Test || mode == RunMode::Milestone22Test || mode == RunMode::Milestone23Test || mode == RunMode::Milestone24Test);
    const bool usePost = useArt || mode == RunMode::Milestone17Test;
    volumetricLighting_ = usePost || playingV2() || mode == RunMode::Milestone16Test;
    renderer_.setVolumetricLighting(volumetricLighting_);
    renderer_.setPostProcessing(usePost || playingV2());
    renderer_.setPostEffects(postEffects_);
    renderer_.setMuseumArt(useArt);
    if (playingV2()) renderer_.prepareRegionalReflections();
    renderer_.setGeometryPreview(graybox_.has_value());
    updateExposureTitle(0.0);
}

LevelDefinition Application::readLevel(const std::string& name) const {
    const char* file = name == "museum-v2-play" ? "levels/museum-v2-play.json" :
                       name == "museum-v2" ? "levels/museum-v2.json" : "levels/museum.json";
    auto level = loadLevel(assetRoot_ / file, name);
    if (graybox_ && !graybox_->region.empty()) {
        const auto region = std::find_if(level.regions.begin(), level.regions.end(),
            [this](const LevelRegion& candidate) { return candidate.name == graybox_->region; });
        if (region == level.regions.end()) throw std::runtime_error("Unknown graybox region: " + graybox_->region);
        level.playerSpawn = region->spawn;
    }
    return level;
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
    caseOpen_ = !world_.definition().caseSwitch;
    caseLiftProgress_ = 1.0f;
    if (graybox_ && graybox_->unlock && !caseOpen_) {
        caseOpen_ = true;
        auto glass = world_.transform(ObjectId::DisplayGlass);
        glass.center.y += 2.2f;
        world_.setTransform(ObjectId::DisplayGlass, glass);
    }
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

void Application::run() {
    std::printf("OpenGL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    GLFWwindow* window = window_.handle();
    int width, height;
    if (mode_ == RunMode::SmokeTest) {
        glfwGetFramebufferSize(window, &width, &height);
        drawTestCube(width, height);
        renderer_.verifyDepth(width, height);
        return;
    }
    if (mode_ == RunMode::Milestone2Test) {
        verifyMilestone2();
        return;
    }
    if (mode_ == RunMode::Milestone3Test) {
        verifyMilestone3();
        return;
    }
    if (mode_ == RunMode::Milestone4Test) {
        verifyMilestone4();
        return;
    }
    if (mode_ == RunMode::Milestone5Test) {
        verifyMilestone5();
        return;
    }
    if (mode_ == RunMode::Milestone6Test) {
        verifyMilestone6();
        return;
    }
    if (mode_ == RunMode::Milestone7Test) {
        verifyMilestone7();
        return;
    }
    if (mode_ == RunMode::Milestone8Test) {
        verifyMilestone8();
        return;
    }
    if (mode_ == RunMode::Milestone9Test) {
        verifyMilestone9();
        return;
    }

    if (mode_ == RunMode::Milestone10Test) {
        verifyMilestone10();
        return;
    }
    if (mode_ == RunMode::Milestone11Test) {
        verifyMilestone11();
        return;
    }
    if (mode_ == RunMode::Milestone12Test) {
        verifyMilestone12();
        return;
    }
    if (mode_ == RunMode::Milestone13Test) {
        verifyMilestone13();
        return;
    }
    if (mode_ == RunMode::Milestone14Test) {
        verifyMilestone14();
        return;
    }
    if (mode_ == RunMode::Milestone15Test) {
        verifyMilestone15();
        return;
    }
    if (mode_ == RunMode::Milestone16Test) {
        verifyMilestone16();
        return;
    }
    if (mode_ == RunMode::Milestone17Test) {
        verifyMilestone17();
        return;
    }
    if (mode_ == RunMode::Milestone18Test) {
        verifyMilestone18();
        return;
    }

    if (mode_ == RunMode::Milestone24Test) {
        verifyMilestone24();
        return;
    }
    if (mode_ == RunMode::Milestone27bTest) {
        verifyMilestone27b();
        return;
    }
    if (mode_ == RunMode::Milestone30Test) {
        verifyMilestone30();
        return;
    }
    if (mode_ == RunMode::Milestone28Test) {
        verifyMilestone28();
        return;
    }
    if (mode_ == RunMode::Milestone23Test) {
        verifyMilestone23();
        return;
    }
    if (mode_ == RunMode::Milestone22Test) {
        verifyMilestone22();
        return;
    }
    if (mode_ == RunMode::Milestone20Test) {
        verifyMilestone20();
        return;
    }
    if (mode_ == RunMode::Milestone19Test) {
        verifyMilestone19();
        return;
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
            glfwWaitEventsTimeout(0.1);
            lastTime = glfwGetTime();
            continue;
        }

        const double now = glfwGetTime();
        advance(now - lastTime, actions);
        input.captureCursor(session_.playing());
        lastTime = now;
        drawFrame(width, height);
        drawSessionPanel(width, height);
        drawDebugPanel(width, height);
        updateExposureTitle(now);
        glfwSwapBuffers(window);
    }
}

bool Application::shouldQuit(const InputActions& actions) const {
    return (session_.state() == SessionState::Title && actions.pause) ||
           (!session_.playing() && actions.quit);
}

void Application::advance(double elapsed, const InputActions& actions) {
    const auto state = session_.state();
    if (state == SessionState::Title) {
        if (actions.confirm) {
            session_.restart();
        }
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
        accumulator_ = 0.0;
        interactPending_ = false;
        decoyPending_ = false;
        moveCratePending_ = false;
        toggleLightPending_ = false;
        switchLevelPending_ = false;
        resetScenePending_ = false;
        return;
    }
    if (playingV2() && state == SessionState::Failed && playerMotion_.pose().gesture == Gesture::Shock) {
        // A short cosmetic reaction after the game clock and all AI have stopped.
        for (double left = std::min(elapsed,.1); left > 0; left -= fixedStep) {
            playerMotion_.animate({player_.position(),{},player_.yaw(),player_.crouching()},
                                  float(std::min(left,fixedStep)));
        }
    }
    if (!session_.playing() && !actions.resetScene &&
        !(actions.confirm && (state == SessionState::Failed || state == SessionState::Escaped))) {
        return;
    }
    if (actions.toggleDebug) {
        showDebug_ = !showDebug_;
    }
    if (actions.guardView && !guards_.empty()) {
        const std::size_t next = guardView_ ? *guardView_ + 1 : 0;
        guardView_ = next < guards_.size() ? std::optional<std::size_t>{next} : std::nullopt;
    }
    moveCratePending_ = !graybox_ && !playingV2() && (moveCratePending_ != actions.moveCrate);
    interactPending_ = (!graybox_ || graybox_->unlock) && !guardView_ && (interactPending_ != actions.interact);
    decoyPending_ = !graybox_ && !guardView_ && (decoyPending_ || actions.throwDecoy);
    resetScenePending_ = resetScenePending_ || actions.resetScene || !session_.playing();
    switchLevelPending_ = !graybox_ && (switchLevelPending_ != actions.switchLevel);
    toggleLightPending_ = !graybox_ && !playingV2() && (toggleLightPending_ != actions.toggleLight);
    if (actions.holdPatrol && !playingV2()) {
        holdPatrol_ = !holdPatrol_;
        nextExposureTitleUpdate_ = 0.0;
    }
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
    if (actions.toggleShadowCaching) {
        shadowCaching_ = !shadowCaching_;
        renderer_.setShadowCaching(shadowCaching_);
        showShadowStats_ = true;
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
    camera_.orbit(actions.lookX, actions.lookY);

    accumulator_ += resetScenePending_ ? fixedStep : std::min(elapsed, maxFrameTime);
    // Allow for roundoff when frame intervals add up to an exact simulation step.
    while (accumulator_ + 1e-9 >= fixedStep) {
        if (resetScenePending_ || switchLevelPending_) {
            std::string next = levelName_;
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
            resetScenePending_ = false;
            switchLevelPending_ = false;
            try {
                world_.reload(readLevel(next));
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
            } catch (const std::exception& error) {
                if (mode_ != RunMode::Interactive) {
                    throw;
                }
                std::fprintf(stderr, "%s\n", error.what());
                accumulator_ = 0.0;
                break;
            }
            playerExposure_ = {};
            session_.restart();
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
            const auto device = grab_.held() ? std::nullopt : switchTarget();
            if (device) {
                const auto& config = world_.definition().switches[*device];
                monitorFor(config).suspend(config.seconds);
                gestureAt(Gesture::Press,config.entity);
            } else if (!grab_.held() && !caseOpen_ && caseSwitchInReach()) {
                gestureAt(Gesture::Press,*world_.definition().caseSwitch);
                caseOpen_ = true;
                caseLiftStartY_ = world_.transform(ObjectId::DisplayGlass).center.y;
                caseLiftProgress_ = 0.0f;
            } else if (!grab_.held() && canCollectExhibit()) {
                gestureAt(Gesture::Collect,world_.definition().objective);
                session_.collect();
            } else {
                grab_.toggle(world_, collision_, player_.position());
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
            grab_.move(world_, collision_, player_, std::clamp(direction.x, -1.0f, 1.0f),
                       static_cast<float>(fixedStep));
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
            if (auto foot = playerMotion_.animate(input,float(fixedStep))) particles_.footstep(*foot);
        } else {
            playerMotion_.step(std::hypot(after.x-before.x,after.z-before.z),player_.crouching(),float(fixedStep));
        }
        if (impact) {
            const bool broken = world_.breakLight(impact->object);
            particles_.impact(impact->sound.position);
            if (broken) {
                particles_.shatter(impact->contact);
                playerExposure_ = {};
            }
            if (mode_ == RunMode::Interactive) {
                const auto clip = assetRoot_ / (broken ? "audio/glass-break.wav" : "audio/bell.wav");
                PlaySoundW(clip.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
            }
        }
        updateGuards(sounds);
        accumulator_ = std::max(0.0, accumulator_ - fixedStep);
        if (!session_.playing()) {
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
            if (foot) particles_.footstep(*foot);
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
        monitor.step(static_cast<float>(fixedStep), player, collision_,
            !region || std::find(region->monitors.begin(), region->monitors.end(), id) != region->monitors.end());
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
    if (graybox_) return false;
    if (playingV2()) return true;
    return mode_ == RunMode::Interactive || mode_ == RunMode::Milestone12Test ||
           mode_ == RunMode::Milestone13Test || mode_ == RunMode::Milestone14Test ||
           mode_ == RunMode::Milestone15Test || mode_ == RunMode::Milestone17Test ||
           mode_ == RunMode::Milestone18Test || mode_ == RunMode::Milestone19Test;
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

bool Application::canCollectExhibit() const {
    if (!caseOpen_ || caseLiftProgress_ < 1.0f) return false;
    if (session_.carrying() || !usesSession()) {
        return false;
    }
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
    overlay.waterTime = static_cast<float>(session_.elapsed());
    overlay.particles = &particles_.active();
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
    if (usesSession() && session_.playing() && !guardView_) {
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

std::optional<Vec3> Application::aimedLamp() const {
    if (fixedCamera_ || guardView_) return std::nullopt;
    const auto view = currentView(playerTransform());
    const Vec3 end{view.eye.x + 13.0f * view.forward.x, view.eye.y + 13.0f * view.forward.y,
                   view.eye.z + 13.0f * view.forward.z};
    const auto hit = collision_.castSegment(view.eye, end, CollisionMask::Solid);
    if (!hit) return std::nullopt;
    const auto target = world_.breakableLampTarget(hit->object);
    const auto feet = player_.position();
    constexpr float reach = 6.5f;
    if (!target || std::hypot(target->x - feet.x, target->y - feet.y - 0.75f, target->z - feet.z) > reach)
        return std::nullopt;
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

void Application::drawFrame(int width, int height, bool useLighting) {
    const Transform player = playerTransform();
    const auto view = currentView(player);
    SceneSnapshot scene = world_.snapshot();
    if (useLighting) {
        scene.lights = activeLights();
        playerExposure_.update(scene, player, renderer_.pollLightProbes(scene));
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

void Application::drawSessionPanel(int width, int height) {
    if (comparingWallLamps_) {
        panel_.draw(width, height, "Wall lamps off", "Comparison paused", "K  Restore and resume", PanelPosition::TopLeft);
        return;
    }
    if (graybox_ && session_.playing()) {
        panel_.draw(width, height, "Museum v2 graybox", "Follow the rooms to the west exit.",
                    graybox_->unlock ? "E  Grab  |  C  Overhead  |  R  Reset" : "C  Overhead  |  R  Reset  |  Esc  Pause",
                    PanelPosition::TopLeft);
        return;
    }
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
            detail = caseOpen_ ? (playingV2() ? "Case open. Follow the workshop door to the gallery." : "Case open. Return to reception.") :
                (playingV2() ? "E  Raise the cover and watch through the window." : "E  Raise the exhibit glass cover");
        } else if (canCollectExhibit()) {
            detail = "E  Take exhibit";
        } else if (target) {
            detail = *target == ObjectId::LampStand ? "E  Grab lamp stand" :
                     *target == ObjectId::Crate ? "E  Grab crate" : "E  Grab cover crate";
        } else if (playingV2()) {
            const auto* region = world_.region();
            const std::string area = region ? region->name : "";
            if (area == "A") detail = "Q  Throw a bell over the low rail by the gate.";
            else if (area == "D") detail = shutdown > 0 ? "Monitor offline. Cross now." : "Find the shutdown panel beside the lane.";
            else if (area == "F") {
                const auto& lights = world_.regionalLights();
                const bool nearWorkLight = std::any_of(lights.begin(), lights.end(), [&](const SceneLight& lamp) {
                    return lamp.breakableFixture && !lamp.broken &&
                           std::hypot(lamp.position.x - feet.x, lamp.position.y - feet.y - .75f,
                                      lamp.position.z - feet.z) <= 6.5f;
                });
                detail = caseOpen_ ? "Follow the workshop door to the gallery." :
                    nearWorkLight ? "North console  |  V to aim at the work light" :
                    "Find the console in the north observation room.";
            }
            else if (area == "G" || area.rfind("G-West-", 0) == 0) detail = "Move the lamp or the crate to shade the lane.";
            else if (area == "I") detail = "Keep the crate between you and the red light.";
            else detail = "Follow the next doorway.";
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
    baseTitle += graybox_ ? "Museum v2 graybox" : playingV2() ? "Museum v2" : areaName(levelName_, player_.position());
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
    if (showShadowStats_ || showDebug_) {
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

    char title[368];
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

void Application::verifyMilestone30() {
    const auto require = [](bool pass, const char* message) {
        if (!pass) throw std::runtime_error(std::string("M30: ") + message);
    };
    const auto distance = [](Vec3 a, Vec3 b) {
        return std::hypot(a.x-b.x, a.y-b.y, a.z-b.z);
    };
    InputActions start;
    start.confirm = true;
    advance(fixedStep,start);
    const Vec3 sideLight = {4,2,3};
    const auto upright = playerProbePoints(playerTransform(),sideLight);
    InputActions low;
    low.crouch = true;
    for (int i=0;i<40;++i) advance(fixedStep,low);
    const auto down = playerProbePoints(playerTransform(),sideLight);
    require(std::abs(upright[0].y-down[0].y-.51f)<.001f &&
            std::abs(upright[1].y-down[1].y-.30f)<.001f &&
            std::abs(upright[2].y-down[2].y-.072f)<.001f &&
            playerMotion_.pose().crouch>.99f,"crouch probes or pose");
    InputActions pause;
    pause.pause = true;
    advance(fixedStep,pause);
    const auto frozen = playerMotion_.pose();
    const auto patrol = guardMotions_.at(1).pose();
    for (int i=0;i<30;++i) advance(fixedStep,{});
    require(playerMotion_.pose().time==frozen.time && playerMotion_.pose().sway==frozen.sway &&
            guardMotions_[1].pose().time==patrol.time && guardMotions_[1].pose().scan==patrol.scan,
            "motion continued during pause");
    advance(fixedStep,pause);
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep,reset);
    require(playerMotion_.pose().time==0 && guardMotions_[1].pose().time==0 &&
            !player_.crouching() && particles_.active().empty(),"restart retained animation state");

    for (float speed : {1.f,1.5f,3.f,5.f}) {
        CharacterMotion motion;
        MotionInput input{{},{0,0,speed/60},0,speed==1.5f,speed==1.f};
        int contacts = 0, planted = 0;
        for (int tick=0;tick<120;++tick) {
            const auto before = motion.pose();
            input.feet.z += input.delta.z;
            if (motion.animate(input,float(fixedStep))) ++contacts;
            const auto pose = motion.pose();
            for (int i=0;i<2;++i) {
                const auto a = before.feetOffset[i], b = pose.feetOffset[i];
                if (tick>15 && a.y==0 && b.y==0) {
                    require(std::abs(b.z+input.delta.z-a.z)<.0001f,"support foot slipped");
                    ++planted;
                }
            }
        }
        require(contacts>=3 && planted>60,"missing contacts");
        input.yaw = 1.57f;
        input.delta = {};
        motion.animate(input,float(fixedStep));
        require(motion.pose().head>motion.pose().body && motion.pose().body>0 &&
                motion.pose().recoil>0,"turn lead or stopping recoil");
    }

    const Transform crate = world_.transform(static_cast<ObjectId>(54));
    CharacterMotion push;
    MotionInput input{{28,0,-52.02f},{},0,false,true,&crate};
    for (int i=0;i<40;++i) push.animate(input,float(fixedStep));
    const auto pose = push.pose();
    for (auto hand : pose.hands)
        require(std::abs(input.feet.z+hand.z+.038f-crate.center.z+crate.halfSize.z)<.001f,
                "palm missed box face");
    require(pose.grip>.99f && pose.hands[1].x-pose.hands[0].x>.35f,"grip did not settle");

    int lamps = 0;
    for (const auto& guard : guards_) {
        if (!guard.flashlight()) continue;
        ++lamps;
        CharacterMotion motion;
        MotionInput move{guard.position(),{},guard.yaw(),false,false,nullptr,true,false,0,true};
        for (int i=0;i<40;++i) motion.animate(move,float(fixedStep));
        const auto sweep = *guard.flashlight(motion.pose());
        require(std::abs(motion.pose().scan)>.09f,"no flashlight sweep");
        move.alert = .8f;
        for (int i=0;i<40;++i) motion.animate(move,float(fixedStep));
        const auto raised = *guard.flashlight(motion.pose());
        Vec3 hand;
        characterParts(guard.position(),guard.yaw(),1.72f,motion.pose(),true,&hand);
        const auto parts = styledParts(guard.position(),guard.yaw(),1.72f,motion.pose(),true);
        require(distance(parts.back().transform.center,hand)<.001f &&
                std::abs(distance(hand,raised.position)-.20f)<.001f &&
                raised.direction.y>sweep.direction.y+.1f,"flashlight detached or not raised");
    }
    require(lamps==2,"unexpected flashlight count");
    std::printf("M30 contacts, reaction, grip, crouch probes, flashlight, pause and restart passed.\n");
}

void Application::verifyMilestone28() {
    const auto at = [&](Vec3 feet) {
        player_.spawn(feet, 0);
        world_.updateRegion(feet);
        return world_.currentLook();
    };
    // Walk each doorway in its authored direction, including the westbound F/G seam.
    for (const auto& region : world_.definition().regions) {
        if (!region.lookTransition) continue;
        const auto axis = region.lookTransition->axis;
        const auto& bounds = region.bounds.front();
        const float radius = std::abs(axis.x)*bounds.halfSize.x + std::abs(axis.z)*bounds.halfSize.z;
        const auto sample = [&](float d) {
            return at({bounds.center.x + axis.x*d, 0, bounds.center.z + axis.z*d});
        };
        const auto from = sample(-radius - .01f);
        const auto to = sample(radius + .01f);
        for (int i = 0; i < 17; ++i) {
            const float t = (i + .5f) / 17;
            const auto look = sample((2*t - 1)*radius);
            if (!from || !to || !look || look->environment != from->environment ||
                look->nextEnvironment != to->environment ||
                std::abs(look->environmentMix - t*t*(3 - 2*t)) > .0001f)
                throw std::runtime_error("M30e: reflection discontinuity at " + region.name);
        }
    }
    const auto garden = at({11.67f, 0, -17});
    const auto seam = at({12, 0, -17});
    const auto hall = at({12.33f, 0, -17});
    if (!garden || !seam || !hall ||
        garden->environment != Environment::Garden || hall->environment != Environment::Gallery ||
        seam->environment != garden->environment || seam->nextEnvironment != hall->environment ||
        std::abs(seam->environmentMix - .5f) > .0001f ||
        std::abs(seam->ambientStrength - .5f * (garden->ambientStrength + hall->ambientStrength)) > .0001f ||
        !at({26.67f, 0, -29.2f}) || world_.region()->name != "G") {
        throw std::runtime_error("M28: missing or discontinuous doorway look");
    }
    at({35.25f, 0, -30.6f});
    const auto player = playerTransform();
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto compare = [&](bool lookEnabled, PostEffects effects, bool outline) {
        renderer_.setNightLook(lookEnabled);
        renderer_.setPostEffects(effects);
        renderer_.setOutline(outline);
        drawFrame(width, height);
        glFinish();
        auto scene = world_.snapshot();
        scene.lights = activeLights();
        const auto gpu = renderer_.pollLightProbes(scene);
        if (!gpu) throw std::runtime_error("M28: missing gameplay probe after rendering");
        return std::make_pair(sampleCpuExposure(scene.lights, collision_, player), gpu->exposures.at(0));
    };
    const auto baseline = compare(false, {false, false, true}, false);
    renderer_.setSurfaceDetail(false);
    const auto plain = compare(true, {false, true, true}, true);
    renderer_.setSurfaceDetail(true);
    const auto styled = compare(true, {false, true, true}, true);
    const auto contact = compare(true, {true, true, true}, true);
    renderer_.setGalleryComparison(true, false);
    const auto matte = compare(true, {true, true, true}, true);
    renderer_.setGalleryComparison(true, true);
    const auto effectsOff = compare(true, {false, false, false}, false);
    if (baseline.first.total() < .2f) throw std::runtime_error("M28: expected a meaningful lit baseline");
    for (std::size_t i = 0; i < baseline.first.points.size(); ++i) {
        if (std::abs(baseline.first.points[i] - baseline.second.points[i]) > .06f ||
            std::abs(contact.first.points[i] - matte.first.points[i]) > .00001f ||
            std::abs(contact.second.points[i] - matte.second.points[i]) > .00001f ||
            std::abs(contact.first.points[i] - styled.first.points[i]) > .00001f ||
            std::abs(contact.second.points[i] - styled.second.points[i]) > .00001f ||
            std::abs(plain.first.points[i] - styled.first.points[i]) > .00001f ||
            std::abs(plain.second.points[i] - styled.second.points[i]) > .00001f ||
            std::abs(baseline.first.points[i] - styled.first.points[i]) > .00001f ||
            std::abs(baseline.second.points[i] - styled.second.points[i]) > .00001f ||
            std::abs(styled.first.points[i] - effectsOff.first.points[i]) > .00001f ||
            std::abs(styled.second.points[i] - effectsOff.second.points[i]) > .00001f)
            throw std::runtime_error("M28: visual settings altered gameplay exposure");
    }
    std::printf("M28 look, grade, bloom and outline left gameplay exposure unchanged: CPU %.4f GPU %.4f\n",
                styled.first.total(), styled.second.total());
}

void Application::verifyMilestone27b() {
    const auto require = [](bool good, const char* reason) {
        if (!good) throw std::runtime_error(std::string("M27b: ") + reason);
    };
    const auto place = [&](Vec3 feet) { player_.spawn(feet, 0); world_.updateRegion(feet); };
    const auto snap = [&] {
        auto scene = world_.snapshot();
        scene.lights = activeLights();
        return scene;
    };
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    require(guards_.size() == 5 && guards_.front().id() == 100 && world_.definition().guards.front().hearingDistance == 0,
            "wrong guard setup");
    require(!world_.breakLight(ObjectId::LampHead), "protected lamp can be broken");
    const float crate = world_.transform(ObjectId::Crate).center.x;
    const Vec3 guardBefore = guards_[1].position();
    InputActions debug;
    debug.holdPatrol = debug.toggleLight = debug.moveCrate = true;
    advance(fixedStep, debug);
    require(!holdPatrol_ && world_.light().enabled && world_.transform(ObjectId::Crate).center.x == crate &&
            guards_[1].position().x != guardBefore.x, "public debug actions affect gameplay");

    place({12, 0, -17});
    auto previous = snap();
    require(world_.region()->name == "B/C" && previous.lights[0].id == 9001 && previous.lights[1].id == 310 &&
            previous.lights[2].id == 101 && previous.lights[3].id == 104 &&
            previous.lights[maxExposureLights].id == 200, "B/C has the wrong seam slots");
    const auto oldProbe = playerTransform();
    require(renderer_.captureLightProbes(previous, &oldProbe, 1), "cannot submit an old-region probe");
    place({35.5f, 0, -21});
    auto changed = snap();
    require(world_.region()->name == "D/F" && changed.generation != previous.generation &&
            changed.lights[1].id == 104 && changed.lights[2].id == 311 && changed.lights[3].id == 4 &&
            changed.lights[maxExposureLights].id == 200, "D/F did not bind the expected IDs");
    glFinish();
    require(!renderer_.pollLightProbes(changed), "stale GPU/PBO readback survived switch");
    PlayerExposure exposure;
    exposure.update(changed, playerTransform(), std::nullopt);
    require(!exposure.usesGpu(), "new region did not begin on CPU");
    for (Vec3 feet : {Vec3{21, 0, -29}, Vec3{21, 0, -31}, Vec3{17, 0, -29}}) {
        place(feet);
        const auto player = playerTransform();
        const auto scene = snap();
        require(renderer_.captureLightProbes(scene, &player, 1), "cannot submit gallery probe");
        glFinish();
        const auto ready = renderer_.pollLightProbes(snap());
        require(ready && ready->generation == scene.generation, "new-region readback did not arrive");
        const auto cpu = sampleCpuExposure(scene.lights, collision_, player);
        for (std::size_t i = 0; i < cpu.points.size(); ++i)
            require(std::abs(cpu.points[i] - ready->exposures[0].points[i]) < .06f, "gallery CPU/GPU mismatch");
    }

    const auto checkExposure = [&](Vec3 feet) {
        place(feet);
        const auto player = playerTransform();
        const auto scene = snap();
        require(renderer_.captureLightProbes(scene, &player, 1), "cannot submit interior probe");
        glFinish();
        const auto ready = renderer_.pollLightProbes(snap());
        require(ready && ready->frame == scene.frame, "stale interior probe");
        const auto cpu = sampleCpuExposure(scene.lights, collision_, player);
        const auto gpu = ready->exposures[0];
        std::printf("Interior %.2f %.2f: CPU %.3f %.3f %.3f GPU %.3f %.3f %.3f\n",
                    feet.x, -feet.z, cpu.points[0], cpu.points[1], cpu.points[2],
                    gpu.points[0], gpu.points[1], gpu.points[2]);
        for (std::size_t i = 0; i < cpu.points.size(); ++i)
            require(std::abs(cpu.points[i] - gpu.points[i]) < .06f, "interior CPU/GPU mismatch");
        return cpu.total();
    };
    // An isolated observer faces south at the same distance in both samples.
    const auto moonAlert = [&](float x) {
        const float exposure = checkExposure({x,0,-13.70f});
        GuardRoute route{104, {{x,0,-16.4f}}, std::nullopt, 0.f};
        GuardAI observer(route);
        for (int i = 0; i < 30; ++i)
            observer.step(1.f/60, playerTransform(), exposure, collision_, true);
        std::printf("Moon at %.2f: light %.3f alert %.3f\n", x, exposure, observer.alert());
        return observer.alert();
    };
    const float litAlert = moonAlert(15.98f);
    const float shadowAlert = moonAlert(15.47f);
    require(litAlert > .1f && shadowAlert == 0, "column shadow did not protect the player");
    unsigned wallCount = 0;
    for (const auto& lamp : world_.regionalLights()) {
        if (!lamp.wallLamp) continue;
        ++wallCount;
        const Vec3 feet{lamp.position.x, 0, lamp.position.z};
        require(checkExposure(feet) > .35f, "wall fixture did not illuminate the lane");
        const auto lights = activeLights();
        const auto lit = std::find_if(lights.begin(), lights.begin()+maxExposureLights,
            [&](const auto& l) { return l.enabled && l.id == lamp.id; });
        require(lit != lights.begin()+maxExposureLights && lit->intensity > 0,
                "wall fixture missing from exposure slots");
        // Directly overhead the cap can saturate. Also compare the gradient inside the cone.
        Vec3 edge = feet;
        if (feet.x < 13) edge.x += .95f;
        else edge.z += feet.z < -30 ? .95f : -.95f;
        const float shoulder = checkExposure(edge);
        require(shoulder > 0 && shoulder < 1, "expected unsaturated wall lamp sample");
    }
    require(wallCount == 8, "wall lamp inventory changed");
    place({12.57f, 0, -13.9f});
    const auto clockBefore = session_.elapsed();
    const auto beforeCompare = guards_[1].position();
    const auto frozenPlayer = player_.position();
    InputActions compare;
    compare.toggleWallLamp = true;
    advance(fixedStep, compare);
    InputActions move;
    move.forward = 1;
    move.throwDecoy = move.interact = true;
    advance(.2, move);
    require(comparingWallLamps_ && session_.elapsed() == clockBefore && !noises_.flying() &&
            guards_[1].position().x == beforeCompare.x && player_.position().z == frozenPlayer.z &&
            activeLights()[2].enabled, "wall comparison allowed simulation or disabled a live light");
    advance(fixedStep, compare);
    require(!comparingWallLamps_ && activeLights()[2].enabled && !decoyPending_ && !interactPending_,
            "wall lamp comparison did not resume cleanly");
    place({35.5f, 0, -15.10f});
    InputActions use;
    use.interact = true;
    advance(fixedStep, use);
    require(monitors_[0].remaining() > 5.9f && !activeLights()[maxExposureLights].enabled,
            "panel did not dim the active monitor slot");
    const float remaining = monitors_[0].remaining();
    const auto generation = world_.generation();
    const auto guard = guards_[1].position();
    advance(fixedStep, compare);
    advance(.25, move);
    advance(fixedStep, compare);
    require(monitors_[0].remaining() == remaining && world_.generation() == generation,
            "K comparison changed the shutdown window or lighting generation");
    InputActions pause;
    pause.pause = true;
    advance(fixedStep, pause);
    advance(.25, {});
    require(monitors_[0].remaining() == remaining && guards_[1].position().x == guard.x &&
            world_.generation() == generation, "pause changed monitor time, patrol, or slots");
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    require(monitors_[0].active() && !caseOpen_ && !session_.carrying() && world_.region()->name == "A",
            "restart did not restore defaults");
    for (const auto& route : world_.definition().guards) {
        for (std::size_t i = 0; i < route.waypoints.size(); ++i) {
            const auto a = route.waypoints[i];
            const auto b = route.waypoints[(i + 1) % route.waypoints.size()];
            const Capsule capsule{a, .28f, 1.7f};
            const Vec3 end = collision_.moveCapsule(capsule, {b.x-a.x, b.y-a.y, b.z-a.z});
            require(!collision_.overlaps(capsule) && std::hypot(end.x-b.x, end.z-b.z) < .005f,
                    "patrol leg intersects geometry");
        }
    }
    const auto glassPane = [&](Vec3 from, Vec3 to) {
        const auto solid = collision_.castSegment(from, to, CollisionMask::Solid);
        const auto camera = collision_.castSegment(from, to, CollisionMask::Camera);
        require(solid && camera && solid->object == camera->object &&
                !collision_.castSegment(from, to, CollisionMask::Sight) &&
                !collision_.castSegment(from, to, CollisionMask::Light), "observation pane is not solid and transparent");
    };
    glassPane({7.8f, 1.3f, -9.7f}, {8.6f, 1.3f, -9.7f});
    glassPane({28, 1.4f, -42.5f}, {26, 1.4f, -42.5f});
    const auto& gateGuard = guards_[3];
    require(gateGuard.id() == 103 &&
            !collision_.castSegment({5, 1.3f, -3.55f}, gateGuard.eye(), CollisionMask::Sight) &&
            !collision_.castSegment(gateGuard.eye(), {3.35f, .13f, -7.4f}, CollisionMask::Sight),
            "guard, throw position and bell landing are not visible through W8");
    place({5, 0, -3.55f});
    camera_.face(std::atan2(-1.65f, 3.85f));
    InputActions bell;
    bell.throwDecoy = true;
    advance(fixedStep, bell);
    for (int i = 0; i < 58; ++i) advance(fixedStep, {});
    require(gateGuard.investigatingDecoy(), "bell did not draw the gate guard after glazing");
    advance(fixedStep, reset);

    place({29.8f, 0, -42.5f});
    camera_.face(-1.5707963f);
    require(world_.region()->name == "F" && caseSwitchInReach(), "console is not reachable inside the observation room");
    const auto initialCover = world_.transform(ObjectId::DisplayGlass);
    const auto verifyCoverView = [&] {
        const auto view = currentView(playerTransform());
        const auto cover = world_.transform(ObjectId::DisplayGlass);
        const auto visible = [&](Vec3 point) {
            const auto delta = Vec3{point.x - view.eye.x, point.y - view.eye.y, point.z - view.eye.z};
            const float depth = delta.x * view.forward.x + delta.y * view.forward.y + delta.z * view.forward.z;
            const float vertical = delta.x * view.up.x + delta.y * view.up.y + delta.z * view.up.z;
            const auto hit = collision_.castSegment(view.eye, point, CollisionMask::Sight);
            if (depth <= 0 || std::abs(vertical) >= depth / 1.73f || hit) {
                std::fprintf(stderr, "Console view: eye=(%.2f %.2f %.2f), cover Y=%.2f, depth=%.2f, vertical=%.2f, hit=%u\n",
                    view.eye.x, view.eye.y, view.eye.z, point.y, depth, vertical, hit ? static_cast<unsigned>(hit->object) : 0);
                return false;
            }
            return true;
        };
        require(visible({cover.center.x, cover.center.y + cover.halfSize.y - .02f, cover.center.z}) &&
                visible({cover.center.x, cover.center.y - cover.halfSize.y + .02f, cover.center.z}),
                "case cover is clipped or blocked from the console camera");
    };
    verifyCoverView();
    advance(fixedStep, use);
    for (int i = 0; i < 36; ++i) advance(fixedStep, {});
    require(caseOpen_ && caseLiftProgress_ > 0 && caseLiftProgress_ < 1 &&
            world_.transform(ObjectId::DisplayGlass).center.y > initialCover.center.y,
            "the observation console did not start a real lift");
    verifyCoverView();
    for (int i = 0; i < 38; ++i) advance(fixedStep, {});
    require(caseLiftProgress_ == 1 && !canCollectExhibit(), "lift did not finish or exhibit reachable from observation room");
    verifyCoverView();
    advance(fixedStep, reset);
    require(!caseOpen_ && world_.transform(ObjectId::DisplayGlass).center.y == initialCover.center.y,
            "restart did not lower the display cover");

    const auto regional = [](const SceneLights& lights, std::uint32_t id) -> const SceneLight& {
        const auto found = std::find_if(lights.begin(), lights.end(),
            [id](const SceneLight& light) { return light.id == id; });
        if (found == lights.end()) throw std::runtime_error("M27b: expected regional lamp slot");
        return *found;
    };
    constexpr std::uint32_t workLight = 311;
    const auto initialLights = activeLights();
    require(!regional(initialLights, 310).breakableFixture, "the gate light became breakable");
    const Vec3 throwPosition{35.25f, 0, -30.6f};
    place(throwPosition);
    const auto intact = regional(activeLights(), workLight);
    require(intact.enabled && intact.breakableFixture && !intact.broken, "work light started without an intact bulb");
    const auto bulb = *intact.breakableFixture;
    const auto target = world_.transform(bulb).center;
    const float dx = target.x - throwPosition.x, dz = target.z - throwPosition.z;
    camera_.face(std::atan2(dx, -dz));
    InputActions aim;
    aim.togglePerspective = true;
    aim.lookY = (-std::atan2(target.y - 1.3f, std::hypot(dx, dz)) - .22f) / .003f;
    advance(fixedStep, aim);
    require(aimedLamp().has_value(), "first-person reticle cannot acquire the work light");
    const auto litScene = snap();
    const auto pose = playerTransform();
    const auto lit = sampleCpuExposure(litScene.lights, collision_, pose);
    require(renderer_.captureLightProbes(litScene, &pose, 1), "could not submit intact work-light probes");

    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto captureLamp = [&](const char* filename) {
        drawFrame(width, height);
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
        glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());
        saveFrame(filename, width, height, pixels);
        return pixels;
    };
    const auto beforeLamp = captureLamp("m27b-work-light-before.bmp");
    advance(fixedStep, bell);
    require(regional(activeLights(), workLight).enabled, "light broke before the bell hit it");
    for (int i = 0; i < 90 && regional(activeLights(), workLight).enabled; ++i) advance(fixedStep, {});
    const auto broken = regional(activeLights(), workLight);
    require(!broken.enabled && broken.broken && !aimedLamp() && !world_.breakLight(bulb),
            "bell did not leave a persistently broken work light");
    require(!world_.lampBroken() && world_.light().enabled, "breaking the work light changed the gallery spotlight");
    require(guards_[2].id() == 102 && guards_[2].investigatingDecoy() &&
            std::any_of(particles_.active().begin(), particles_.active().end(),
                [](const EventParticle& particle) { return particle.kind == ParticleKind::Glass; }),
            "shattering did not alert G102 or emit glass");

    const auto darkScene = snap();
    glFinish();
    require(!renderer_.pollLightProbes(darkScene), "old work-light probes survived the break");
    const auto dark = sampleCpuExposure(darkScene.lights, collision_, pose);
    require(lit.total() > dark.total() + .15f, "breaking the work light did not darken the crossing");
    require(renderer_.captureLightProbes(darkScene, &pose, 1), "could not submit broken work-light probes");
    glFinish();
    const auto darkGpu = renderer_.pollLightProbes(snap());
    require(darkGpu && std::abs(darkGpu->exposures[0].total() - dark.total()) < .06f,
            "GPU and CPU disagree after the work light broke");
    captureLamp("m27b-work-light-shatter.bmp");
    for (int i = 0; i < 155; ++i) advance(fixedStep, {});
    const auto afterLamp = captureLamp("m27b-work-light-after.bmp");
    int darkened = 0;
    for (std::size_t i = 0; i < beforeLamp.size(); i += 4)
        if (beforeLamp[i + 1] > afterLamp[i + 1] + 20) ++darkened;
    require(darkened > 100, "work light stayed visibly lit after the break");
    place({12, 0, -17});
    place(throwPosition);
    require(regional(activeLights(), workLight).broken, "crossing regions restored the work light");
    advance(fixedStep, reset);
    place(throwPosition);
    require(regional(activeLights(), workLight).enabled && !regional(activeLights(), workLight).broken,
            "restart did not restore the work light");
    std::printf("M27b observation and work light passed: exposure %.3f -> %.3f, %d darkened pixels\n",
                lit.total(), dark.total(), darkened);
}

void Application::verifyMilestone2() {
    GLFWwindow* window = window_.handle();
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);

    InputActions forward;
    forward.forward = 1.0f;
    for (const int frameRate : {30, 60, 144}) {
        player_ = {};
        accumulator_ = 0.0;
        for (int frame = 0; frame < frameRate; ++frame) {
            advance(1.0 / frameRate, forward);
            drawFrame(width, height, false);
            glfwSwapBuffers(window);
        }
        const Vec3 position = player_.position();
        if (std::abs(position.x) > 0.001f || std::abs(position.z + 3.0f) > 0.001f) {
            throw std::runtime_error("Fixed step test failed: expected 3 meters forward in one second");
        }
        std::printf("%d Hz frame schedule: %.3f m in one simulated second\n", frameRate, -position.z);
    }

    player_ = {};
    accumulator_ = 0.0;
    InputActions turnAndMove = forward;
    turnAndMove.lookX = 500.0f;
    advance(fixedStep, turnAndMove);
    const Vec3 turnedPosition = player_.position();
    if (std::abs(turnedPosition.x - 0.05f) > 0.001f || std::abs(turnedPosition.z) > 0.005f) {
        throw std::runtime_error("Camera test failed: forward movement did not follow the orbit");
    }
    drawFrame(width, height, false);
    renderer_.verifyPlayerCentered(width, height);

    const double originalAspect = static_cast<double>(width) / height;
    drawTestCube(width, height);
    renderer_.verifySquareProjection(width, height);
    glfwSetWindowSize(window, 540, 720);
    glfwPollEvents();
    glfwGetFramebufferSize(window, &width, &height);
    if (width <= 0 || height <= 0 || std::abs(static_cast<double>(width) / height - originalAspect) < 0.1) {
        throw std::runtime_error("Resize test failed: framebuffer aspect did not change");
    }
    drawTestCube(width, height);
    renderer_.verifySquareProjection(width, height);

    InputActions perspective;
    perspective.togglePerspective = true;
    advance(fixedStep, perspective);
    const auto standing = currentView(playerTransform());
    InputActions crouch;
    crouch.crouch = true;
    crouch.lookY = -250.0f;
    advance(fixedStep, crouch);
    const auto crouched = currentView(playerTransform());
    advance(fixedStep, perspective);
    const auto follow = currentView(playerTransform());
    if (!standing.hidePlayer || !crouched.hidePlayer || follow.hidePlayer ||
        std::abs(standing.eye.y - crouched.eye.y - 0.6f) > 0.001f ||
        crouched.forward.y <= 0.0f || std::abs(standing.right.x - follow.right.x) > 0.001f ||
        std::abs(standing.right.z - follow.right.z) > 0.001f) {
        throw std::runtime_error("Camera test failed: perspective switch did not preserve heading or crouched eye height");
    }
}

void Application::verifyMilestone3() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const CameraView view{{0.0f, 0.55f, 4.0f}, {1.0f, 0.0f, 0.0f},
                          {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}};
    // Sample near each crate center at the same height, above the ground.
    const int offset = static_cast<int>(height * 0.28f);
    const int left = width / 2 - offset;
    const int right = width / 2 + offset;
    const auto crateIn = [](const SceneSnapshot& scene) -> const SceneBox& {
        const auto found = std::find_if(scene.boxes.begin(), scene.boxes.end(), [](const SceneBox& box) {
            return box.id == ObjectId::Crate;
        });
        if (found == scene.boxes.end()) {
            throw std::runtime_error("Scene test failed: snapshot lost the crate ID");
        }
        return *found;
    };
    const auto verifyPixels = [&](const SceneSnapshot& scene, int occupiedX, int vacantX) {
        renderer_.beginFrame(width, height, view);
        renderer_.drawOpaqueScene(scene);
        renderer_.verifyCratePixels(occupiedX, vacantX, height / 2, crateIn(scene).brightness);
    };

    const SceneSnapshot initial = world_.snapshot();
    verifyPixels(initial, left, right);

    InputActions move;
    move.moveCrate = true;
    advance(fixedStep / 2.0, move);
    advance(fixedStep / 2.0, {});
    const SceneSnapshot moved = world_.snapshot();
    if (moved.frame != initial.frame + 1 || moved.generation != initial.generation ||
        crateIn(initial).transform.center.x != -2.2f || crateIn(moved).transform.center.x != 2.2f) {
        throw std::runtime_error("Scene test failed: crate move did not publish an independent snapshot");
    }
    verifyPixels(moved, right, left);

    Transform lamp = world_.transform(ObjectId::LampHead);
    lamp.center.y += 1.0f;
    world_.setTransform(ObjectId::LampHead, lamp);
    if (world_.snapshot().lights[0].position.y != lamp.center.y) {
        throw std::runtime_error("Scene test failed: light did not follow its source object");
    }

    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    const SceneSnapshot restored = world_.snapshot();
    if (restored.frame <= moved.frame || restored.generation != initial.generation + 1 ||
        crateIn(restored).transform.center.x != crateIn(initial).transform.center.x ||
        restored.lights[0].source != initial.lights[0].source ||
        restored.lights[0].position.y != initial.lights[0].position.y) {
        throw std::runtime_error("Scene test failed: reset did not restore the initial placement");
    }
    verifyPixels(restored, left, right);
    std::printf("Scene snapshots and pixels verified: crate left, right, then reset left\n");
}

void Application::verifyMilestone4() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    // The points are on the floor behind the two crate presets as seen from the lamp.
    const int offset = static_cast<int>(height * 0.268f);
    const auto sampleFloor = [&] {
        drawFrame(width, height);
        return std::array<int, 2>{readGreen(width / 2 - offset, height / 2),
                                  readGreen(width / 2 + offset, height / 2)};
    };

    InputActions fixedCamera;
    fixedCamera.toggleFixedCamera = true;
    advance(fixedStep, fixedCamera);
    const auto leftShadow = sampleFloor();

    InputActions move;
    move.moveCrate = true;
    advance(fixedStep, move);
    const auto rightShadow = sampleFloor();

    InputActions depth;
    depth.toggleShadowDepth = true;
    advance(fixedStep, depth);
    drawFrame(width, height);
    const int enabledDepth = readGreen(width / 2, height / 2);

    InputActions light;
    light.toggleLight = true;
    advance(fixedStep, light);
    drawFrame(width, height);
    const int disabledDepth = readGreen(width / 2, height / 2);
    advance(fixedStep, depth);
    const auto ambient = sampleFloor();

    std::printf("Floor green channel (left/right): left shadow %d/%d, right shadow %d/%d, lamp off %d/%d\n",
                leftShadow[0], leftShadow[1], rightShadow[0], rightShadow[1], ambient[0], ambient[1]);
    if (std::abs(leftShadow[0] - ambient[0]) > 2 || std::abs(rightShadow[1] - ambient[1]) > 2 ||
        rightShadow[0] < ambient[0] + 8 || leftShadow[1] < ambient[1] + 8 ||
        std::abs(ambient[0] - ambient[1]) > 2) {
        throw std::runtime_error("Spotlight test failed: expected the floor shadow to move and direct light to vanish");
    }
    std::printf("Depth view center: lamp on %d, lamp off %d\n", enabledDepth, disabledDepth);
    if (enabledDepth < 32 || disabledDepth != 0) {
        throw std::runtime_error("Spotlight test failed: depth view did not show and clear the shadow map");
    }
}

void Application::verifyMilestone5() {
    constexpr std::array<Transform, 3> players{{
        {{-2.4f, 0.70f, -5.0f}, {0.34f, 0.70f, 0.29f}},
        {{ 0.0f, 0.70f, -5.0f}, {0.34f, 0.70f, 0.29f}},
        {{ 2.4f, 0.70f, -5.0f}, {0.34f, 0.70f, 0.29f}}
    }};
    world_.setTransform(ObjectId::LampHead, {{0.0f, 3.5f, 0.0f}, {0.32f, 0.18f, 0.38f}});
    world_.setTransform(ObjectId::Crate, {{0.0f, 1.075f, -2.5f}, {0.45f, 1.075f, 0.16f}});
    world_.setTransform(ObjectId::LampStand, {{1.2f, 1.5f, -2.5f}, {0.45f, 1.5f, 0.16f}});
    const auto capture = [&](const SceneSnapshot& scene) {
        if (!renderer_.captureLightProbes(scene, players.data(), static_cast<int>(players.size()))) {
            throw std::runtime_error("Light probe test failed: no free readback slot");
        }
    };

    auto scene = world_.snapshot();
    scene.lights[0].direction = {0.0f, -0.45f, -0.89f};
    capture(scene);
    if (renderer_.pollLightProbes(scene)) {
        throw std::runtime_error("Light probe test failed: returned a result for the submitting frame");
    }

    // Make the fence ready deterministically in the test. Gameplay polls without waiting.
    glFinish();
    const auto result = renderer_.pollLightProbes(world_.snapshot());
    if (!result || result->frame != scene.frame || result->generation != scene.generation ||
        result->latencyFrames != 1 || result->count != static_cast<int>(players.size())) {
        throw std::runtime_error("Light probe test failed: missing or mismatched readback");
    }

    const auto& lit = result->exposures[0];
    const auto& partial = result->exposures[1];
    const auto& dark = result->exposures[2];
    for (const auto& exposure : result->exposures) {
        std::printf("Frame %llu, scene %llu: head %.3f, torso %.3f, feet %.3f, total %.3f\n",
                    static_cast<unsigned long long>(result->frame),
                    static_cast<unsigned long long>(result->generation),
                    exposure.points[0], exposure.points[1], exposure.points[2], exposure.total());
    }
    const auto litPoint = [](float value) { return value > 0.03f && value <= 1.0f; };
    const auto darkPoint = [](float value) { return value >= 0.0f && value < 0.005f; };
    if (!std::all_of(lit.points.begin(), lit.points.end(), litPoint) ||
        !litPoint(partial.points[0]) || !darkPoint(partial.points[1]) || !darkPoint(partial.points[2]) ||
        !std::all_of(dark.points.begin(), dark.points.end(), darkPoint) ||
        !(lit.total() > partial.total() && partial.total() > dark.total())) {
        throw std::runtime_error("Light probe test failed: expected lit, partially covered and dark players");
    }

    capture(world_.snapshot());
    capture(world_.snapshot());
    glFinish();
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    const auto restarted = world_.snapshot();
    if (restarted.generation == scene.generation || renderer_.pollLightProbes(restarted)) {
        throw std::runtime_error("Light probe test failed: old readback survived scene reset");
    }
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    glFinish();
    drawFrame(width, height);
    const auto& comparison = playerExposure_.comparison();
    if (!comparison || comparison->gpu.generation != restarted.generation ||
        comparison->gpu.frame != restarted.frame + 1 || comparison->gpu.count != 1) {
        throw std::runtime_error("Light probe test failed: gameplay did not receive a new-scene result");
    }
    std::printf("Scene reset discarded both pending results; new result arrived after %llu frame\n",
                static_cast<unsigned long long>(comparison->gpu.latencyFrames));
}

void Application::verifyMilestone6() {
    world_.setTransform(ObjectId::ThinWall, {{0.0f, 1.4f, -1.0f}, {2.5f, 1.4f, 0.06f}});
    const auto capsule = player_.capsule();
    const float contactZ = -1.0f + 0.06f + capsule.radius;
    const Vec3 longSweep = collision_.moveCapsule(capsule, {0.0f, 0.0f, -8.0f});
    if (std::abs(longSweep.z - contactZ) > 0.005f) {
        throw std::runtime_error("Collision test failed: swept capsule crossed a thin wall");
    }

    InputActions movement;
    movement.forward = 1.0f;
    movement.sprint = true;
    for (int frame = 0; frame < 30; ++frame) {
        advance(fixedStep, movement);
    }
    const Vec3 stopped = player_.position();
    movement.strafe = 1.0f;
    for (int frame = 0; frame < 20; ++frame) {
        advance(fixedStep, movement);
    }
    const Vec3 slid = player_.position();
    if (std::abs(stopped.z - contactZ) > 0.005f || std::abs(slid.z - contactZ) > 0.005f ||
        slid.x < 1.0f || collision_.overlaps(player_.capsule())) {
        throw std::runtime_error("Collision test failed: sprint or diagonal wall slide");
    }

    ThirdPersonCamera wallCamera;
    wallCamera.orbit(1047.1976f, 0.0f);
    const Vec3 nearTarget{slid.x, 0.8f, slid.z};
    const Vec3 clearTarget{3.1f, 0.8f, slid.z};
    const auto cameraDistance = [&](Vec3 target) {
        const Vec3 eye = wallCamera.view(target, collision_).eye;
        return std::hypot(eye.x - target.x, eye.y - target.y, eye.z - target.z);
    };
    const float shortened = cameraDistance(nearTarget);
    const float unobstructed = cameraDistance(clearTarget);
    if (shortened <= 0.0f || shortened > 0.25f || std::abs(unobstructed - 5.5f) > 0.005f) {
        throw std::runtime_error("Collision test failed: follow camera did not shorten and recover");
    }
    std::printf("Thin wall: sprint stopped at z %.3f, slide continued to x %.3f; camera %.3f/%.3f m near/clear\n",
                stopped.z, slid.x, shortened, unobstructed);

    world_.reset();
    const Vec3 glassNear{4.4f, 1.25f, -3.8f};
    const Vec3 glassFar{4.4f, 1.25f, -5.8f};
    const auto glass = collision_.castSegment(glassNear, glassFar, CollisionMask::Solid);
    const auto glassCamera = collision_.castSegment(glassNear, glassFar, CollisionMask::Camera);
    const auto base = collision_.castSegment({4.4f, 0.35f, -3.8f}, {4.4f, 0.35f, -5.8f},
                                             CollisionMask::Light);
    if (!glass || glass->object != ObjectId::DisplayGlass || !glassCamera ||
        glassCamera->object != ObjectId::DisplayGlass ||
        collision_.castSegment(glassNear, glassFar, CollisionMask::Light | CollisionMask::Sight) ||
        !base || base->object != ObjectId::DisplayBase) {
        throw std::runtime_error("Collision test failed: display glass or base query mask");
    }

    world_.setTransform(ObjectId::LampHead, {{0.0f, 3.5f, 0.0f}, {0.32f, 0.18f, 0.38f}});
    const Transform blocker{{0.0f, 1.5f, -2.5f}, {0.7f, 1.5f, 0.16f}};
    const Transform testPlayer{{0.0f, 0.7f, -5.0f}, {0.26f, 0.70f, 0.22f}};
    const auto measureExposure = [&] {
        auto scene = world_.snapshot();
        scene.lights[0].direction = {0.0f, -0.45f, -0.89f};
        if (!renderer_.captureLightProbes(scene, &testPlayer, 1)) {
            throw std::runtime_error("Collision test failed: could not submit GPU light probes");
        }
        glFinish();
        const auto result = renderer_.pollLightProbes(world_.snapshot());
        if (!result || result->frame != scene.frame) {
            throw std::runtime_error("Collision test failed: missing GPU light probe readback");
        }
        return result->exposures.front().total();
    };
    const Transform initialGlass = world_.transform(ObjectId::DisplayGlass);
    world_.setTransform(ObjectId::DisplayGlass, blocker);
    const float throughGlass = measureExposure();
    world_.setTransform(ObjectId::DisplayGlass, initialGlass);
    world_.setTransform(ObjectId::DisplayBase, blocker);
    const float throughBase = measureExposure();
    if (throughGlass < 0.10f || throughBase > 0.005f) {
        throw std::runtime_error("Collision test failed: GPU shadow masks disagree with light ray masks");
    }
    std::printf("Glass/base GPU exposure at the same blocker position: %.3f/%.3f\n",
                throughGlass, throughBase);
}

void Application::verifyMilestone7() {
    constexpr Transform player{{0.0f, 0.70f, -5.0f}, {0.26f, 0.70f, 0.22f}};
    constexpr Transform lamp{{0.0f, 3.5f, 0.0f}, {0.32f, 0.18f, 0.38f}};
    Transform blocker{{2.5f, 1.5f, -2.5f}, {0.70f, 1.5f, 0.16f}};
    const auto snapshot = [&] {
        auto scene = world_.snapshot();
        scene.lights[0].direction = {0.0f, -0.45f, -0.89f};
        return scene;
    };
    const auto submit = [&](const SceneSnapshot& scene) {
        if (!renderer_.captureLightProbes(scene, &player, 1)) {
            throw std::runtime_error("M7 test failed: could not submit probes");
        }
        glFinish();
    };
    const auto compare = [&] {
        world_.setTransform(ObjectId::DisplayBase, blocker);
        const auto sampled = snapshot();
        playerExposure_.update(sampled, player, std::nullopt);
        submit(sampled);
        const auto next = snapshot();
        playerExposure_.update(next, player, renderer_.pollLightProbes(next));
        const auto& pair = playerExposure_.comparison();
        if (!pair || pair->gpu.frame != sampled.frame || pair->gpu.generation != sampled.generation ||
            !playerExposure_.usesGpu()) {
            throw std::runtime_error("M7 test failed: CPU and GPU samples did not match by frame");
        }
        return *pair;
    };
    const auto log = [](const char* label, const ExposureComparison& pair) {
        const auto& gpu = pair.gpu.exposures.front();
        const auto& cpu = pair.cpu;
        std::printf("%s frame %llu scene %llu delay %llu: CPU %.3f/%.3f/%.3f = %.3f; GPU %.3f/%.3f/%.3f = %.3f\n",
                    label, static_cast<unsigned long long>(pair.gpu.frame),
                    static_cast<unsigned long long>(pair.gpu.generation),
                    static_cast<unsigned long long>(pair.gpu.latencyFrames),
                    cpu.points[0], cpu.points[1], cpu.points[2], cpu.total(),
                    gpu.points[0], gpu.points[1], gpu.points[2], gpu.total());
    };

    world_.setTransform(ObjectId::LampHead, lamp);
    const auto bright = compare();
    blocker.center.x = 0.0f;
    const auto dark = compare();
    blocker.center.x = blocker.halfSize.x;
    const auto edge = compare();
    log("Bright", bright);
    log("Dark", dark);
    log("Penumbra", edge);
    const auto& brightGpu = bright.gpu.exposures.front();
    const auto& darkGpu = dark.gpu.exposures.front();
    const auto& edgeGpu = edge.gpu.exposures.front();
    for (std::size_t i = 0; i < brightGpu.points.size(); ++i) {
        if (!(bright.cpu.points[i] > 0.10f &&
              std::abs(bright.cpu.points[i] - brightGpu.points[i]) < 0.005f &&
              dark.cpu.points[i] == 0.0f && darkGpu.points[i] < 0.005f)) {
            throw std::runtime_error("M7 test failed: bright or dark CPU/GPU mismatch");
        }
    }
    if (!(edgeGpu.total() > darkGpu.total() + 0.01f &&
          edgeGpu.total() < brightGpu.total() - 0.01f &&
          std::abs(edge.cpu.total() - edgeGpu.total()) > 0.01f)) {
        throw std::runtime_error("M7 test failed: expected fractional GPU visibility at the shadow edge");
    }

    // Withhold a real completed readback across frames to simulate a slow GPU.
    blocker.center.x = 2.5f;
    const auto fresh = compare();
    const auto delayed = snapshot();
    playerExposure_.update(delayed, player, std::nullopt);
    if (!playerExposure_.usesGpu() || delayed.frame - fresh.gpu.frame != 2) {
        throw std::runtime_error("M7 test failed: GPU sample must remain valid for two frames");
    }
    submit(delayed);
    Transform distantLamp = lamp;
    distantLamp.center.x = 50.0f;
    world_.setTransform(ObjectId::LampHead, distantLamp);
    playerExposure_.update(snapshot(), player, std::nullopt);
    if (playerExposure_.usesGpu() || playerExposure_.selected().total() != 0.0f) {
        throw std::runtime_error("M7 test failed: timeout did not use the current CPU result");
    }
    world_.setTransform(ObjectId::LampHead, lamp);
    playerExposure_.update(snapshot(), player, std::nullopt);
    const float restored = playerExposure_.selected().total();
    if (playerExposure_.usesGpu() || restored < 0.10f) {
        throw std::runtime_error("M7 test failed: CPU input did not respond to the lamp position");
    }
    world_.setTransform(ObjectId::LampHead, distantLamp);
    const auto lateFrame = snapshot();
    playerExposure_.update(lateFrame, player, renderer_.pollLightProbes(lateFrame));
    const auto late = playerExposure_.comparison();
    if (playerExposure_.usesGpu() || playerExposure_.selected().total() != 0.0f ||
        !late || late->gpu.frame != delayed.frame || late->gpu.latencyFrames != 3 ||
        std::abs(late->cpu.total() - restored) > 0.005f) {
        throw std::runtime_error("M7 test failed: late readback was not aligned or replaced the current input");
    }
    world_.setTransform(ObjectId::LampHead, lamp);
    compare();
    std::printf("Timeout used CPU as the lamp moved: 0.000 -> %.3f -> 0.000; fresh GPU recovered\n", restored);
}

void Application::verifyMilestone8() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto step = [&](float x, float forward, int frames) {
        InputActions move;
        move.strafe = x;
        move.forward = forward;
        for (int i = 0; i < frames; ++i) {
            advance(fixedStep, move);
        }
    };
    InputActions topDown;
    topDown.toggleFixedCamera = true;
    InputActions interact;
    interact.interact = true;
    InputActions reset;
    reset.resetScene = true;
    const auto sampleLane = [&] {
        drawFrame(width, height);
        const float pixelsPerMeter = height * 1.73f / 20.0f;
        const int x = width / 2 + static_cast<int>(-1.915f * pixelsPerMeter);
        return std::array<int, 3>{
            readGreen(x, height / 2 + static_cast<int>((-2.0f + 1.78f) * pixelsPerMeter)),
            readGreen(x, height / 2 + static_cast<int>((-2.0f + 1.55f) * pixelsPerMeter)),
            readGreen(x, height / 2 + static_cast<int>((-2.0f + 1.32f) * pixelsPerMeter))
        };
    };
    advance(fixedStep, topDown);
    const auto initial = sampleLane();
    InputActions light;
    light.toggleLight = true;
    advance(fixedStep, light);
    const auto ambient = sampleLane();
    advance(fixedStep, light);
    advance(fixedStep, interact);
    if (grab_.held()) {
        throw std::runtime_error("M8 test failed: grabbed an object out of reach");
    }

    step(-1.0f, 0.0f, 44);
    step(0.0f, 1.0f, 38);
    const Vec3 beforePush = player_.position();
    const float crateStart = world_.transform(ObjectId::Crate).center.x;
    advance(fixedStep / 2.0, interact);
    advance(fixedStep / 2.0, {});
    if (grab_.held() != ObjectId::Crate) {
        throw std::runtime_error("M8 test failed: could not grab crate");
    }
    step(1.0f, 0.0f, 45);
    const Vec3 stopped = player_.position();
    const float crateStop = world_.transform(ObjectId::Crate).center.x;
    step(1.0f, 0.0f, 15);
    if (std::abs(crateStop + 1.401f) > 0.005f ||
        std::abs((stopped.x - beforePush.x) - (crateStop - crateStart)) > 0.001f ||
        std::abs(stopped.z - beforePush.z) > 0.001f ||
        player_.position().x != stopped.x || world_.transform(ObjectId::Crate).center.x != crateStop) {
        throw std::runtime_error("M8 test failed: crate and player did not stop together");
    }
    step(-1.0f, 0.0f, 10);
    const float pulled = world_.transform(ObjectId::Crate).center.x;
    if (pulled > crateStop - 0.25f ||
        std::abs((player_.position().x - stopped.x) - (pulled - crateStop)) > 0.001f) {
        throw std::runtime_error("M8 test failed: could not pull the crate away from the stop");
    }
    step(1.0f, 0.0f, 15);
    advance(fixedStep, interact);
    step(0.0f, -1.0f, 30);
    if (grab_.held() || player_.position().z < stopped.z + 1.0f ||
        std::abs(world_.transform(ObjectId::Crate).center.x - crateStop) > 0.001f) {
        throw std::runtime_error("M8 test failed: player could not move freely after release");
    }
    const auto crateLane = sampleLane();

    advance(fixedStep, reset);
    advance(fixedStep, topDown);
    step(0.0f, 1.0f, 87);
    const Vec3 beforeLamp = player_.position();
    advance(fixedStep, interact);
    if (grab_.held() != ObjectId::LampStand) {
        throw std::runtime_error("M8 test failed: could not grab lamp stand");
    }
    step(-1.0f, 0.0f, 125);
    const float standX = world_.transform(ObjectId::LampStand).center.x;
    if (std::abs(standX + 3.2f) > 0.001f ||
        std::abs(player_.position().x - beforeLamp.x - standX) > 0.001f ||
        std::abs(world_.snapshot().lights[0].position.x - standX) > 0.001f ||
        world_.transform(ObjectId::Crate).center.x != crateStart) {
        throw std::runtime_error("M8 test failed: lamp stand, light and player did not move together");
    }
    const auto lampLane = sampleLane();
    for (std::size_t i = 0; i < initial.size(); ++i) {
        std::printf("Exit lane %zu green: initial %d, crate %d, lamp %d, ambient %d\n",
                    i + 1, initial[i], crateLane[i], lampLane[i], ambient[i]);
    }
    for (std::size_t i = 0; i < initial.size(); ++i) {
        if (initial[i] < ambient[i] + 8 || std::abs(crateLane[i] - ambient[i]) > 2 ||
            std::abs(lampLane[i] - ambient[i]) > 2) {
            throw std::runtime_error("M8 test failed: both routes must shade all marked exit lane samples");
        }
    }
    advance(fixedStep, reset);
    if (grab_.held() || world_.transform(ObjectId::Crate).center.x != crateStart ||
        world_.snapshot().lights[0].position.x != 0.0f) {
        throw std::runtime_error("M8 test failed: reset did not restore interaction state");
    }
    std::printf("Crate stopped at x %.3f with player at x %.3f; lamp rail ended at x %.3f\n",
                crateStop, stopped.x, standX);
}

void Application::verifyMilestone9() {
    const auto exhibition = world_.snapshot();
    const auto exhibitionCrate = world_.transform(ObjectId::Crate);
    const auto exhibitionLamp = world_.transform(ObjectId::LampHead);
    InputActions topDown;
    topDown.toggleFixedCamera = true;
    advance(fixedStep, topDown);
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    const int exhibitionFloor = readGreen(width / 3, height / 3);

    InputActions switchLevel;
    switchLevel.switchLevel = true;
    advance(fixedStep, switchLevel);
    const auto courtyard = world_.snapshot();
    if (levelName_ != "courtyard" || courtyard.generation != exhibition.generation + 1 ||
        courtyard.boxes.size() == exhibition.boxes.size() || player_.position().z != 2.0f ||
        world_.transform(ObjectId::Crate).center.x != 1.8f ||
        world_.definition().objective != static_cast<ObjectId>(15) || world_.definition().guards.empty()) {
        throw std::runtime_error("M9 test failed: courtyard data did not replace the exhibition");
    }
    advance(fixedStep, topDown);
    drawFrame(width, height);
    if (readGreen(width / 3, height / 3) == exhibitionFloor) {
        throw std::runtime_error("M9 test failed: courtyard did not render its own floor");
    }
    const auto crateHit = collision_.castSegment({1.8f, 0.55f, -2.7f}, {1.8f, 0.55f, -4.7f},
                                                 CollisionMask::Solid);
    if (!crateHit || crateHit->object != ObjectId::Crate) {
        throw std::runtime_error("M9 test failed: courtyard collider was not installed");
    }

    advance(fixedStep, switchLevel);
    auto crate = exhibitionCrate;
    auto lamp = exhibitionLamp;
    crate.center.x += 1.0f;
    lamp.center.x -= 2.0f;
    world_.setTransform(ObjectId::Crate, crate);
    world_.setTransform(ObjectId::LampHead, lamp);
    world_.toggleLight();
    const auto modified = world_.snapshot();
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    const auto restored = world_.snapshot();
    if (levelName_ != "exhibition" || restored.generation != modified.generation + 1 ||
        world_.transform(ObjectId::Crate).center.x != exhibitionCrate.center.x ||
        restored.lights[0].position.x != exhibitionLamp.center.x || !restored.lights[0].enabled ||
        player_.position().z != 0.0f || world_.definition().objective != ObjectId::DisplayBase) {
        throw std::runtime_error("M9 test failed: reload did not restore exhibition state");
    }
    std::printf("Loaded and rendered exhibition and courtyard; reload restored the lamp and crate\n");
}

void Application::verifyMilestone10() {
    InputActions setup;
    setup.switchLevel = true;
    setup.holdPatrol = true;
    advance(fixedStep, setup);
    if (guards_.size() != 1 || guards_.front().position().z != -4.0f) {
        throw std::runtime_error("M10 test failed: courtyard guard was not initialized");
    }
    const Transform player{{0.0f, 0.7f, -1.0f}, {0.26f, 0.7f, 0.22f}};
    const auto& route = world_.definition().guards.front();
    GuardAI a(route);
    GuardAI b(route);
    bool moved = false;
    for (int i = 0; i < 240; ++i) {
        a.step(static_cast<float>(fixedStep), player, 0.0f, collision_, false);
        b.step(static_cast<float>(fixedStep), player, 0.0f, collision_, false);
        const auto p = a.position();
        if (p.z < -4.001f || p.z > -2.799f || p.z != b.position().z || a.yaw() != b.yaw()) {
            throw std::runtime_error("M10 test failed: patrol replay or waypoint bounds");
        }
        moved = moved || p.z > -3.5f;
    }
    if (!moved || std::abs(a.position().z - b.position().z) > 0.001f) {
        throw std::runtime_error("M10 test failed: guard did not follow route");
    }

    SceneBoxes blocked = world_.boxes();
    blocked.push_back({ObjectId::ThinWall, {{0.0f, 1.0f, -2.5f}, {1.0f, 1.0f, 0.06f}}, 1.0f});
    GuardAI occluded(route);
    occluded.step(static_cast<float>(fixedStep), player, 1.0f, CollisionWorld(blocked), true);
    Transform behind = player;
    behind.center.z = -5.0f;
    GuardAI rear(route);
    rear.step(static_cast<float>(fixedStep), behind, 1.0f, collision_, true);
    if (occluded.seesPlayer() || rear.seesPlayer() || occluded.alert() != 0.0f || rear.alert() != 0.0f) {
        throw std::runtime_error("M10 test failed: guard saw through a wall or outside its cone");
    }

    InputActions forward;
    forward.forward = 1.0f;
    for (int i = 0; i < 60; ++i) {
        advance(fixedStep, forward);
    }
    for (int i = 0; i < 300; ++i) {
        advance(fixedStep, {});
    }
    if (!guards_.front().detected() || guards_.front().alert() != 1.0f) {
        throw std::runtime_error("M10 test failed: lit player did not trigger detection");
    }
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    if (guards_.front().detected() || guards_.front().alert() != 0.0f ||
        guards_.front().position().z != -4.0f) {
        throw std::runtime_error("M10 test failed: reload did not reset guard");
    }
    InputActions dark;
    dark.toggleLight = true;
    advance(fixedStep, dark);
    for (int i = 0; i < 60; ++i) {
        advance(fixedStep, forward);
    }
    for (int i = 0; i < 300; ++i) {
        advance(fixedStep, {});
    }
    if (guards_.front().seesPlayer() || guards_.front().alert() != 0.0f) {
        throw std::runtime_error("M10 test failed: dark player was seen from three meters");
    }

    for (int i = 0; i < 30; ++i) {
        advance(fixedStep, forward);
    }
    for (int i = 0; i < 60; ++i) {
        advance(fixedStep, {});
    }
    const float nearDarkAlert = guards_.front().alert();
    if (!guards_.front().seesPlayer() || nearDarkAlert < 0.25f || guards_.front().detected()) {
        throw std::runtime_error("M10 test failed: guard did not gain alert at close range with the lamp off");
    }
    InputActions back;
    back.forward = -1.0f;
    for (int i = 0; i < 30; ++i) {
        advance(fixedStep, back);
    }
    for (int i = 0; i < 120; ++i) {
        advance(fixedStep, {});
    }
    if (guards_.front().seesPlayer() || guards_.front().alert() != 0.0f) {
        throw std::runtime_error("M10 test failed: alert did not decay after leaving dark detection range");
    }

    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    InputActions topDown;
    topDown.toggleFixedCamera = true;
    advance(fixedStep, topDown);
    drawFrame(width, height);
    const int guardY = height / 2 + static_cast<int>(height * 1.73f / (10.0f - 1.70f));
    const int guardGreen = readGreen(width / 2, guardY);
    if (guardGreen < 115 || guardGreen > 160) {
        throw std::runtime_error("M10 test failed: guard missing in rendered courtyard");
    }
    std::printf("Patrol replay matched; lit alert 100%%; rear and occluded alert 0%%; reload cleared detection\n");
    std::printf("Lamp off: alert 0%% at 3 m, %.1f%% at 1.5 m, then 0%% after retreat\n",
                nearDarkAlert * 100.0f);
}

void Application::verifyMilestone11() {
    InputActions courtyard;
    courtyard.switchLevel = true;
    advance(fixedStep, courtyard);
    InputActions reset;
    reset.resetScene = true;
    InputActions light;
    light.toggleLight = true;
    InputActions forward;
    forward.forward = 1.0f;
    forward.crouch = true;
    advance(fixedStep, light);
    for (int i = 0; i < 30; ++i) {
        advance(fixedStep, forward);
    }
    if (guards_.front().activity() != GuardActivity::Patrol) {
        throw std::runtime_error("M11 test failed: distant crouch steps interrupted patrol");
    }

    advance(fixedStep, reset);
    advance(fixedStep, light);
    forward.crouch = false;
    forward.sprint = true;
    for (int i = 0; i < 12; ++i) {
        advance(fixedStep, forward);
    }
    const Vec3 listener = guards_.front().position();
    const Vec3 runner = player_.position();
    if (guards_.front().activity() != GuardActivity::Investigate || guards_.front().alert() != 0.0f ||
        std::hypot(listener.x - runner.x, listener.z - runner.z) <= 4.0f) {
        throw std::runtime_error("M11 test failed: sprint did not trigger sound-only investigation");
    }

    advance(fixedStep, reset);
    InputActions topDown;
    topDown.toggleFixedCamera = true;
    topDown.toggleLight = true;
    advance(fixedStep, topDown);
    InputActions strafe;
    strafe.strafe = 1.0f;
    for (int i = 0; i < 24; ++i) {
        advance(fixedStep, strafe);
    }
    InputActions decoy;
    decoy.throwDecoy = true;
    advance(fixedStep / 2.0, decoy);
    advance(fixedStep / 2.0, {});
    if (!noises_.decoyPosition() || guards_.front().activity() != GuardActivity::Patrol) {
        throw std::runtime_error("M11 test failed: decoy should fly before emitting sound");
    }
    const float launchPitch = noises_.decoyPose()->pitch;
    advance(fixedStep, {});
    if (!noises_.decoyPose() || noises_.decoyPose()->pitch == launchPitch)
        throw std::runtime_error("M11 test failed: airborne bell did not rotate");
    for (int i = 0; i < 60 && guards_.front().activity() == GuardActivity::Patrol; ++i) {
        advance(fixedStep, {});
    }
    const auto landing = noises_.decoyPosition();
    if (!landing || std::abs(landing->y) > 0.01f || guards_.front().activity() != GuardActivity::Investigate) {
        throw std::runtime_error("M11 test failed: guard did not react to decoy landing");
    }

    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    const float pixelScale = height * 1.73f / (2.0f * (10.0f - landing->y - 0.18f));
    const int px = width / 2 + static_cast<int>(landing->x * pixelScale);
    const int py = height / 2 + static_cast<int>((-2.0f - landing->z) * pixelScale);
    std::array<unsigned char, 20 * 20 * 4> visible{}, background{};
    glReadPixels(px-10, py-10, 20, 20, GL_RGBA, GL_UNSIGNED_BYTE, visible.data());
    const auto savedNoises = noises_;
    noises_ = {};
    drawFrame(width,height);
    glReadPixels(px-10, py-10, 20, 20, GL_RGBA, GL_UNSIGNED_BYTE, background.data());
    noises_ = savedNoises;
    int bellPixels = 0;
    for (std::size_t i=0; i<visible.size(); i+=4)
        if (std::abs(visible[i]-background[i]) + std::abs(visible[i+1]-background[i+1]) > 12) ++bellPixels;
    if (bellPixels < 12) throw std::runtime_error("M11 test failed: bell missing at the sound source");
    for (int i = 0; i < 150 && guards_.front().activity() == GuardActivity::Investigate; ++i) {
        advance(fixedStep, {});
    }
    const Vec3 search = guards_.front().position();
    const float arrival = std::hypot(search.x - landing->x, search.z - landing->z);
    if (guards_.front().activity() != GuardActivity::Search || arrival > 0.32f) {
        throw std::runtime_error("M11 test failed: guard did not reach the decoy");
    }
    for (int i = 0; i < 170; ++i) {
        advance(fixedStep, {});
    }
    if (guards_.front().activity() != GuardActivity::Search) {
        throw std::runtime_error("M11 test failed: search ended before three seconds");
    }
    for (int i = 0; i < 160 && guards_.front().activity() != GuardActivity::Patrol; ++i) {
        advance(fixedStep, {});
    }
    if (guards_.front().activity() != GuardActivity::Patrol || guards_.front().alert() != 0.0f) {
        throw std::runtime_error("M11 test failed: guard did not resume patrol without visual contact");
    }
    advance(fixedStep, reset);
    if (noises_.decoyPosition() || guards_.front().activity() != GuardActivity::Patrol) {
        throw std::runtime_error("M11 test failed: reload did not clear noise state");
    }
    std::printf("Crouch passed quietly; sprint triggered investigation. Decoy reached within %.3f m; guard searched and returned with 0%% alert\n",
                arrival);
}

void Application::verifyMilestone12() {
    InputActions quit;
    quit.quit = true;
    InputActions confirm;
    confirm.confirm = true;
    InputActions pause;
    pause.pause = true;
    if (!shouldQuit(pause) || !shouldQuit(quit)) {
        throw std::runtime_error("M12 test failed: title did not accept quit shortcuts");
    }
    InputActions interact;
    interact.interact = true;
    InputActions reset;
    reset.resetScene = true;
    const auto walk = [&](float strafe, float forward, int steps, bool crouch = false) {
        InputActions actions;
        actions.strafe = strafe;
        actions.forward = forward;
        actions.crouch = crouch;
        for (int i = 0; i < steps; ++i) {
            advance(fixedStep, actions);
        }
    };
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    drawSessionPanel(width, height);
    std::vector<unsigned char> panelPixels(static_cast<std::size_t>(width) * 40 * 4);
    glReadPixels(0, height / 2, width, 40, GL_RGBA, GL_UNSIGNED_BYTE, panelPixels.data());
    std::size_t ink = 0;
    for (std::size_t i = 0; i < panelPixels.size(); i += 4) {
        ink += panelPixels[i] > 220 && panelPixels[i + 1] > 230 && panelPixels[i + 2] > 230;
    }
    walk(0.0f, 1.0f, 60);
    if (ink < 40 || session_.state() != SessionState::Title || session_.elapsed() != 0.0 ||
        player_.position().z != 0.0f) {
        throw std::runtime_error("M12 test failed: title did not render or simulated gameplay");
    }
    advance(fixedStep, confirm);
    if (shouldQuit(pause) || shouldQuit(quit)) {
        throw std::runtime_error("M12 test failed: play state accepted a menu quit shortcut");
    }
    advance(fixedStep, interact);
    if (session_.carrying()) {
        throw std::runtime_error("M12 test failed: collected an exhibit from spawn");
    }
    walk(-1.0f, 0.0f, 38);
    walk(0.0f, 1.0f, 31);
    if (!session_.missingExhibit() || !session_.playing()) {
        throw std::runtime_error("M12 test failed: exit did not require the exhibit");
    }

    advance(fixedStep, pause);
    if (!shouldQuit(quit) || shouldQuit(pause)) {
        throw std::runtime_error("M12 test failed: pause menu quit or resume shortcut");
    }
    const auto pausedTime = session_.elapsed();
    const auto pausedPlayer = player_.position();
    const auto pausedGuard = guards_.front().position();
    const auto pausedAlert = guards_.front().alert();
    walk(1.0f, 0.0f, 120);
    if (session_.state() != SessionState::Paused || session_.elapsed() != pausedTime ||
        player_.position().x != pausedPlayer.x || guards_.front().position().x != pausedGuard.x ||
        guards_.front().alert() != pausedAlert) {
        throw std::runtime_error("M12 test failed: pause advanced the simulation");
    }
    advance(fixedStep, pause);
    walk(0.0f, -1.0f, 31);
    walk(1.0f, 0.0f, 126);
    walk(0.0f, 1.0f, 140, true);
    advance(fixedStep, interact);
    if (!session_.carrying() || !session_.playing() || session_.missingExhibit()) {
        throw std::runtime_error("M12 test failed: could not take the exhibit in the exhibition");
    }
    walk(0.0f, -1.0f, 140, true);
    walk(-1.0f, 0.0f, 126);
    walk(0.0f, 1.0f, 31);
    const auto finishTime = session_.elapsed();
    walk(0.0f, 1.0f, 60);
    if (session_.state() != SessionState::Escaped || session_.elapsed() != finishTime || !shouldQuit(quit)) {
        throw std::runtime_error("M12 test failed: exit did not settle exactly once");
    }

    const auto verifyReset = [&] {
        if (!session_.playing() || session_.carrying() || session_.elapsed() != 0.0 || session_.alerts() != 0 ||
            session_.missingExhibit() || session_.detectedBy() || grab_.held() || noises_.decoyPosition() ||
            guards_.front().alert() != 0.0f || guards_.front().detected()) {
            throw std::runtime_error("M12 test failed: restart leaked previous run state");
        }
    };
    advance(fixedStep, confirm);
    verifyReset();
    InputActions courtyard;
    courtyard.switchLevel = true;
    courtyard.holdPatrol = true;
    advance(fixedStep, courtyard);
    walk(0.0f, 1.0f, 60);
    walk(0.0f, 0.0f, 300);
    if (session_.state() != SessionState::Failed || !session_.detectedBy() ||
        session_.detectedBy()->kind != DetectionKind::Guard || session_.detectedBy()->id != 101u || session_.alerts() != 1 ||
        !shouldQuit(quit)) {
        throw std::runtime_error("M12 test failed: detection did not record guard and alert");
    }
    advance(fixedStep, confirm);
    verifyReset();
    walk(0.0f, 1.0f, 30);
    advance(fixedStep, reset);
    verifyReset();

    GameSession simultaneous(false);
    simultaneous.collect();
    const auto& exit = world_.definition().exit;
    simultaneous.step(fixedStep, exit.center, exit, 1, DetectionSource{DetectionKind::Guard, 101u});
    if (simultaneous.state() != SessionState::Failed) {
        throw std::runtime_error("M12 test failed: extraction overrode detection on the same step");
    }
    std::printf("Title rendered; early exit blocked; pause froze state; exhibition escaped in %.2f s; "
                "detection and three restarts verified\n", finishTime);
}

void Application::verifyMilestone13() {
    const auto act = [&](const InputActions& actions) { advance(fixedStep, actions); };
    const auto walk = [&](float x, float forward, int ticks, bool crouch = false) {
        InputActions move;
        move.strafe = x;
        move.forward = forward;
        move.crouch = crouch;
        for (int i = 0; i < ticks; ++i) {
            act(move);
        }
    };
    InputActions start;
    start.confirm = true;
    InputActions reset;
    reset.resetScene = true;
    InputActions interact;
    interact.interact = true;
    InputActions top;
    top.toggleFixedCamera = true;
    InputActions diagnostic;
    diagnostic.toggleDebug = true;
    InputActions patrol;
    patrol.holdPatrol = true;
    InputActions tab;
    tab.guardView = true;
    const auto enterHall = [&] {
        const auto before = world_.snapshot();
        walk(0, 1, 136);
        if (player_.position().z > 5.3f || player_.position().z < 5.1f) {
            throw std::runtime_error("M13 test failed: could not enter vestibule");
        }
        visitCaseSwitchForTest();
        distractLookoutForTest();
        walk(1, 0, 67);
        act(interact);
        walk(0, 1, 104);
        const auto after = world_.snapshot();
        if (std::abs(player_.position().z) > 0.02f || std::abs(player_.position().x - 3.35f) > 0.02f ||
            levelName_ != "museum" || before.generation != after.generation || session_.elapsed() < 5.0) {
            throw std::runtime_error("M13 test failed: hall traversal changed session or hit a wall");
        }
    };
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto lane = [&] {
        drawFrame(width, height);
        const float scale = height * 1.73f / 20.0f;
        const int x = width / 2 + static_cast<int>(-1.915f * scale);
        return std::array<int, 3>{readGreen(x, height / 2 + static_cast<int>(-0.22f * scale)),
                                  readGreen(x, height / 2 + static_cast<int>(-0.45f * scale)),
                                  readGreen(x, height / 2 + static_cast<int>(-0.68f * scale))};
    };
    const auto guardSeesLane = [&] {
        const Transform crouched{{-1.915f, 0.40f, -1.55f}, {0.26f, 0.40f, 0.22f}};
        auto lights = world_.lights();
        GuardAI guard(world_.definition().guards.front());
        if (auto flashlight = guard.flashlight()) lights[2] = *flashlight;
        const float exposure = sampleCpuExposure(lights, collision_, crouched).total();
        guard.step(static_cast<float>(fixedStep), crouched, exposure, collision_, true);
        return guard.seesPlayer();
    };
    act(start);
    enterHall();
    act(patrol);
    act(top);
    const auto bright = lane();
    if (!guardSeesLane()) {
        throw std::runtime_error("M13 test failed: marked lane did not expose the player while lit");
    }
    walk(-1, 0, 111);
    walk(0, 1, 38, true);
    walk(0, 1, 38, true);
    if (grab_.target(world_, collision_, player_.position()) != ObjectId::Crate) {
        throw std::runtime_error("M13 test failed: crate prompt target missing");
    }
    act(interact);
    if (grab_.held() != ObjectId::Crate || sceneOverlay(world_.snapshot(), playerTransform()).markers.size() < 5) {
        throw std::runtime_error("M13 test failed: held crate arrows missing");
    }
    walk(1, 0, 45);
    act(interact);
    walk(0, -1, 38);
    const auto crateShade = lane();
    if (guardSeesLane()) {
        throw std::runtime_error("M13 test failed: crate shadow did not protect the crouched player");
    }
    act(patrol);
    act(top);
    walk(1, 0, 116);
    walk(0, 1, 140, true);
    act(interact);
    if (!session_.carrying()) {
        throw std::runtime_error("M13 test failed: could not collect the exhibit after crossing areas");
    }
    walk(-1, 0, 22);
    walk(0, 1, 103);
    act(interact);
    walk(-1, 0, 230);
    act(interact);
    walk(-1, 0, 22);
    if (session_.state() != SessionState::Escaped || showDebug_) {
        throw std::runtime_error("M13 test failed: continuous run did not escape with debugging hidden");
    }

    act(reset);
    enterHall();
    act(patrol);
    act(top);
    walk(-1, 0, 67);
    walk(0, 1, 174, true);
    act(interact);
    if (grab_.held() != ObjectId::LampStand) {
        throw std::runtime_error("M13 test failed: lamp stand could not be reached from the courtyard");
    }
    walk(-1, 0, 125);
    act(interact);
    walk(0, -1, 174, true);
    const auto lampShade = lane();
    for (std::size_t i = 0; i < bright.size(); ++i) {
        if (bright[i] < crateShade[i] + 8 || bright[i] < lampShade[i] + 8 ||
            std::abs(crateShade[i] - lampShade[i]) > 2) {
            throw std::runtime_error("M13 test failed: both routes must shade the marked lane");
        }
    }
    if (guardSeesLane()) {
        throw std::runtime_error("M13 test failed: redirected shadow did not protect the crouched player");
    }

    act(diagnostic);
    const auto overlays = sceneOverlay(world_.snapshot(), playerTransform());
    const float probeOffset = overlays.markers.at(1).center.y - overlays.markers.at(3).center.y;
    if (!showDebug_ || overlays.markers.size() < 25 || probeOffset < 0.1f) {
        throw std::runtime_error("M13 test failed: debug light, probes, or guard cone missing");
    }
    drawFrame(width, height);
    drawSessionPanel(width, height);
    const int debugX = width - 12 - 460 + 2;
    const int beforeDebug = readGreen(debugX, 28);
    drawDebugPanel(width, height);
    if (readGreen(debugX, 28) < beforeDebug + 30) {
        throw std::runtime_error("M13 test failed: F1 panel not visible at the bottom right");
    }
    const Vec3 position = player_.position();
    act(tab);
    drawFrame(width, height);
    walk(1, 0, 30);
    if (guardView_ != 0 || player_.position().x != position.x ||
        sceneOverlay(world_.snapshot(), playerTransform()).viewingGuard != guards_[0].id()) {
        throw std::runtime_error("M13 test failed: guard view did not preserve player position");
    }
    act(tab);
    if (guardView_ != 1) {
        throw std::runtime_error("M13 test failed: Tab skipped the courtyard guard");
    }
    act(tab);
    if (guardView_ != 2 || guards_[2].id() != 103) throw std::runtime_error("Lookout view missing");
    act(tab);
    if (guardView_ != 3 || guards_[3].id() != 102) {
        throw std::runtime_error("Workshop guard view missing");
    }
    act(tab);
    act(diagnostic);
    if (guardView_ || showDebug_) {
        throw std::runtime_error("M13 test failed: debug controls could not return to normal play");
    }
    std::printf("Single-session museum route escaped; lane green bright/crate/lamp %d/%d/%d; "
                "interaction markers, debug geometry and both guard views verified\n",
                bright[1], crateShade[1], lampShade[1]);
}

void Application::verifyMilestone14() {
    const auto column = world_.transform(world_.definition().switches.front().entity);
    const Capsule approach{{column.center.x,0,column.center.z + 1.0f}, 0.22f, 1.40f};
    const auto stopped = collision_.moveCapsule(approach, {0,0,-1.0f});
    if (stopped.z < column.center.z + column.halfSize.z + approach.radius - 0.01f)
        throw std::runtime_error("M14 switch pedestal did not stop the player capsule");
    const auto act = [&](const InputActions& actions) { advance(fixedStep, actions); };
    const auto walk = [&](float x, float forward, int ticks, bool sprint = false) {
        InputActions move;
        move.strafe = x;
        move.forward = forward;
        move.sprint = sprint;
        for (int i = 0; i < ticks; ++i) {
            act(move);
        }
    };
    InputActions start;
    start.confirm = true;
    InputActions reset;
    reset.resetScene = true;
    InputActions interact;
    interact.interact = true;
    InputActions pause;
    pause.pause = true;
    InputActions debug;
    debug.toggleDebug = true;
    const auto toSwitch = [&] {
        walk(0, 1, 136);
        visitCaseSwitchForTest();
        distractLookoutForTest();
        walk(1, 0, 67);
        if (!switchTarget() || !monitors_.front().active()) {
            throw std::runtime_error("M14 test failed: cannot reach a safe, active vestibule switch");
        }
    };
    const auto failedBy = [&](std::uint32_t id) {
        const auto detector = session_.detectedBy();
        return session_.state() == SessionState::Failed && detector &&
               detector->kind == DetectionKind::Monitor && detector->id == id;
    };
    act(start);
    toSwitch();
    walk(0, 1, 104);
    if (!failedBy(200)) {
        throw std::runtime_error("M14 test failed: vestibule monitor did not independently detect the player");
    }
    act(reset);
    toSwitch();
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    renderer_.setPostProcessing(true);
    renderer_.setMuseumArt(true);
    InputActions top;
    top.toggleFixedCamera = true;
    act(top);
    const auto floorRed = [&](float x, float z) {
        const auto camera = currentView(playerTransform());
        const float scale = height * 1.73f / (2.0f * camera.eye.y);
        std::array<unsigned char, 4> pixel{};
        glReadPixels(width / 2 + static_cast<int>((x - camera.eye.x) * scale),
                     height / 2 + static_cast<int>((camera.eye.z - z) * scale),
                     1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        return static_cast<int>(pixel[0]);
    };
    drawFrame(width, height);
    const int monitorOn = floorRed(3.35f, 3.25f);
    SceneLights activeLights{};
    addMonitorLights(activeLights);
    act(interact);
    const float offline = monitors_.front().remaining();
    SceneLights offlineLights{};
    addMonitorLights(offlineLights);
    if (offline < 5.9f || !activeLights[maxExposureLights].enabled ||
        offlineLights[maxExposureLights].enabled || !offlineLights[maxExposureLights + 1].enabled) {
        throw std::runtime_error("M14 test failed: switch did not disable only its own red projection");
    }
    drawFrame(width, height);
    const int monitorOff = floorRed(3.35f, 3.25f);
    if (monitorOn < monitorOff + 18) {
        throw std::runtime_error("M14 test failed: the switch did not darken the rendered red footprint");
    }
    act(top);
    walk(0, 0, 30);
    const float beforeRepeat = monitors_.front().remaining();
    act(interact);
    if (monitors_.front().remaining() >= beforeRepeat) {
        throw std::runtime_error("M14 test failed: repeated switch use extended the shutdown");
    }
    act(pause);
    const float paused = monitors_.front().remaining();
    walk(0, 0, 120);
    if (monitors_.front().remaining() != paused) {
        throw std::runtime_error("M14 test failed: paused shutdown timer advanced");
    }
    act(pause);
    walk(-1, 0, 67);
    walk(0, 0, 293);
    if (!monitors_.front().active() || !monitors_.back().active()) {
        throw std::runtime_error("M14 test failed: timer did not restore surveillance");
    }
    distractLookoutForTest();
    walk(1, 0, 67);
    act(interact);
    walk(0, 1, 104);
    if (!session_.playing() || std::abs(player_.position().z) > 0.02f) {
        throw std::runtime_error("M14 test failed: six seconds did not permit walking to the exhibition");
    }
    const auto toRail = [&] {
        walk(1, 0, 21);
        walk(0, 1, 70);
        act(interact);
        if (!session_.carrying()) {
            throw std::runtime_error("M14 test failed: could not collect the exhibit");
        }
        walk(-1, 0, 22);
        walk(0, 1, 103);
        if (!session_.playing() || std::abs(player_.position().z + 8.65f) > 0.03f ||
            grab_.target(world_, collision_, player_.position()) != static_cast<ObjectId>(54)) {
            throw std::runtime_error("M14 test failed: cover not reachable from the safe side");
        }
    };
    for (const bool sprint : {false, true}) {
        toRail();
        InputActions cutLights;
        cutLights.toggleLight = true;
        act(cutLights);
        // 60% of normal walking speed matches the crate's 1.8 m/s track speed.
        walk(sprint ? -1.0f : -0.6f, 0, sprint ? 83 : 230, sprint);
        if (!failedBy(201)) {
            throw std::runtime_error("M14 test failed: uncovered player bypassed the permanent monitor in darkness");
        }
        if (!sprint) {
            act(reset);
            toSwitch();
            act(interact);
            walk(0, 1, 104);
        }
    }

    act(reset);
    if (!monitors_.front().active() || !monitors_.back().active() || monitors_.front().alert() != 0.0f ||
        monitors_.back().alert() != 0.0f || world_.transform(static_cast<ObjectId>(54)).center.x != 3.3f) {
        throw std::runtime_error("M14 test failed: reload leaked monitor or cover state");
    }
    toSwitch();
    act(interact);
    walk(0, 1, 104);
    toRail();
    act(interact);
    if (grab_.held() != static_cast<ObjectId>(54)) {
        throw std::runtime_error("M14 test failed: dedicated cover could not be grabbed");
    }
    const float initialPitch = currentView(playerTransform()).forward.y;
    InputActions tilt;
    tilt.lookY = -80.0f;
    act(tilt);
    const float higher = currentView(playerTransform()).forward.y;
    tilt.lookY = 160.0f;
    act(tilt);
    const float lower = currentView(playerTransform()).forward.y;
    if (initialPitch < -0.90f || higher < initialPitch + 0.1f || lower > initialPitch - 0.1f) {
        throw std::runtime_error("M14 test failed: third-person pitch was locked while dragging the cover");
    }
    tilt.lookY = -80.0f;
    act(tilt);
    act(top);
    if (currentView(playerTransform()).forward.y != -1.0f) {
        throw std::runtime_error("M14 test failed: explicit overhead camera was unavailable in the extraction lane");
    }
    act(top);
    InputActions perspective;
    perspective.togglePerspective = true;
    act(perspective);
    if (!currentView(playerTransform()).hidePlayer) {
        throw std::runtime_error("M14 test failed: the first-person camera did not enter the extraction lane");
    }
    walk(-1, 0, 170);
    act(debug);
    const auto protectedOverlay = sceneOverlay(world_.snapshot(), playerTransform());
    if (!session_.playing() || monitors_.back().alert() != 0.0f ||
        protectedOverlay.blockedPoints.empty() || !protectedOverlay.exposedPoints.empty()) {
        throw std::runtime_error("M14 test failed: cover did not block scan points during traversal");
    }
    const Transform revealed{{0.0f, 0.70f, -8.65f}, {0.26f, 0.70f, 0.22f}};
    Monitor peek(monitors_.back().definition());
    peek.step(static_cast<float>(fixedStep), revealed, collision_);
    if (peek.alert() <= 0.0f) {
        throw std::runtime_error("M14 test failed: stepping beyond cover did not restart alert");
    }
    drawFrame(width, height);
    drawSessionPanel(width, height);
    drawDebugPanel(width, height);
    walk(-1, 0, 60);
    act(interact);
    walk(-1, 0, 22);
    if (session_.state() != SessionState::Escaped || monitors_.back().alert() != 0.0f) {
        throw std::runtime_error("M14 test failed: covered route did not permit extraction");
    }

    // Read the same patch of floor with a blocker in and out of the red light's path.
    const Monitor fixture({202, {0.0f, 3.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, 0.65f, 5.0f, true});
    auto fixtureScene = world_.snapshot();
    fixtureScene.lights = {};
    fixtureScene.lights[maxExposureLights] = fixture.projection();
    fixtureScene.boxes = {{ObjectId::Ground, {{0.0f, -0.15f, 0.0f}, {5.0f, 0.15f, 5.0f}}, 0.6f}};
    const CameraView fixtureView{{0.0f, 8.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                                 {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};
    const Transform fixturePlayer{{-20.0f, 0.7f, 0.0f}, {0.25f, 0.7f, 0.25f}};
    const auto sampleProjection = [&] {
        ++fixtureScene.frame;
        renderer_.pollLightProbes(fixtureScene);
        renderer_.drawLitScene(width, height, fixtureView, fixtureScene, fixturePlayer, false, {}, {}, {}, {});
        const int x = width / 2 + static_cast<int>(0.90f * height * 1.73f / 16.0f);
        std::array<unsigned char, 4> pixel{};
        glReadPixels(x, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        return static_cast<int>(pixel[0]);
    };
    const int uncoveredRed = sampleProjection();
    fixtureScene.boxes.push_back({ObjectId::Crate, {{0.45f, 1.5f, 0.0f}, {0.14f, 0.15f, 0.30f}}, 0.6f});
    const int coveredRed = sampleProjection();
    fixtureScene.boxes.back().transform.center.x = 1.8f;
    const int restoredRed = sampleProjection();
    fixtureScene.lights[maxExposureLights].enabled = false;
    const int unlitRed = sampleProjection();
    if (uncoveredRed < coveredRed + 18 || std::abs(uncoveredRed - restoredRed) > 2 ||
        std::abs(coveredRed - unlitRed) > 2) {
        throw std::runtime_error("M14 test failed: the box did not produce a moving shadow in the red projection");
    }
    Monitor fringe({203, {0.0f, 2.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 0.65f, 5.0f, true});
    fixtureScene.boxes.clear();
    const CollisionWorld emptyCollision(fixtureScene.boxes);
    Transform approaching{{0.0f, 2.0f, 4.70f}, {0.26f, 0.70f, 0.26f}};
    fringe.step(static_cast<float>(fixedStep), approaching, emptyCollision);
    approaching.center = {1.95f, 2.0f, 2.70f};
    fringe.step(static_cast<float>(fixedStep), approaching, emptyCollision);
    if (fringe.alert() != 0.0f) {
        throw std::runtime_error("M14 test failed: radial or angular fringe triggered an early alert");
    }
    approaching.center.x = 1.65f;
    fringe.step(static_cast<float>(fixedStep), approaching, emptyCollision);
    if (fringe.alert() <= 0.0f) {
        throw std::runtime_error("M14 test failed: the visible core did not build alert");
    }

    const CameraView airView{{-6.0f, 2.0f, 3.0f}, {0.0f, 0.0f, 1.0f},
                             {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    renderer_.setVolumetricLighting(true);
    const auto sampleAir = [&] {
        fixtureScene.lights[maxExposureLights] = fringe.projection();
        ++fixtureScene.frame;
        renderer_.pollLightProbes(fixtureScene);
        renderer_.drawLitScene(width, height, airView, fixtureScene, fixturePlayer, false, {}, {}, {}, {});
        std::array<unsigned char, 4> pixel{};
        glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        return static_cast<int>(pixel[0]);
    };
    const int litAir = sampleAir();
    fixtureScene.boxes.push_back({ObjectId::ThinWall, {{0.0f, 2.0f, 1.5f}, {4.0f, 3.0f, 0.10f}}, 0.6f});
    const int shadowedAir = sampleAir();
    fixtureScene.boxes.clear();
    fringe.suspend(6.0f);
    const int offlineAir = sampleAir();
    if (litAir < offlineAir + 12 || std::abs(shadowedAir - offlineAir) > 2) {
        throw std::runtime_error("M14 test failed: monitor beam was missing, leaked through a wall, or survived shutdown");
    }
    std::printf("Vestibule shutdown: %.2f s. Both monitors detected uncovered players; moving cover kept alert at 0%% and enabled extraction\n",
                offline);
    std::printf("Vestibule floor red channel: %d on, %d off. Dragged the cover in first person.\n",
                monitorOn, monitorOff);
    std::printf("Monitor floor red channel: %d exposed, %d covered, %d restored.\n",
                uncoveredRed, coveredRed, restoredRed);
    std::printf("Monitor beam red channel: %d lit, %d behind wall, %d offline. Fringe remained safe.\n",
                litAir, shadowedAir, offlineAir);
}

void Application::verifyMilestone15() {
    const auto frameLights = [&] {
        auto lights = world_.lights();
        addFlashlights(lights);
        return lights;
    };
    const auto before = frameLights();
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    for (int tick = 0; tick < 75; ++tick) advance(fixedStep, {});
    const auto after = frameLights();
    if (!before[1].directional || !before[1].enabled || !after[2].enabled || !after[3].enabled ||
        before[2].direction.x * after[2].direction.x >= 0.0f ||
        before[3].position.x == after[3].position.x) {
        throw std::runtime_error("M15 test failed: moon and guard-mounted flashlights are missing or static");
    }
    InputActions cutLamp;
    cutLamp.toggleLight = true;
    advance(fixedStep, cutLamp);
    const auto unlitLamp = frameLights();
    if (unlitLamp[0].enabled || !unlitLamp[1].enabled || !unlitLamp[2].enabled) {
        throw std::runtime_error("M15 test failed: L affected lights other than the exhibit spotlight");
    }
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    if (renderer_.shadowStats().updated != 5) {
        throw std::runtime_error("M15 test failed: normal rendering did not use the active light shadow maps");
    }
    glFinish();
    renderer_.pollLightProbes(world_.snapshot());

    const std::array<Transform, 2> players{{
        {{-2.0f, 0.55f, 0.0f}, {0.25f, 0.4f, 0.22f}},
        {{ 2.0f, 0.55f, 0.0f}, {0.25f, 0.4f, 0.22f}}
    }};
    SceneSnapshot scene = world_.snapshot();
    ++scene.generation;
    scene.boxes = {{ObjectId::Crate, {{-2.0f, 2.0f, 0.0f}, {0.85f, 0.22f, 0.85f}}, 1.0f}};
    auto spot = before[0];
    spot.position = {0.0f, 8.0f, 0.0f};
    spot.direction = {0.0f, -1.0f, 0.0f};
    spot.innerAngle = 0.40f;
    spot.outerAngle = 0.51f;
    spot.intensity = 5.0f;
    auto moon = before[1];
    moon.position = {0.0f, 2.0f, 0.0f};
    moon.direction = {0.0f, -1.0f, 0.0f};
    scene.lights = {spot, moon};
    const auto measure = [&] {
        if (!renderer_.captureLightProbes(scene, players.data(), static_cast<int>(players.size()))) {
            throw std::runtime_error("M15 test failed: no probe readback slot");
        }
        glFinish();
        ++scene.frame;
        const auto result = renderer_.pollLightProbes(scene);
        if (!result || result->count != static_cast<int>(players.size())) {
            throw std::runtime_error("M15 test failed: missing multi-light readback");
        }
        std::array<float, 2> totals{};
        for (std::size_t i = 0; i < players.size(); ++i) {
            totals[i] = result->exposures[i].total();
            const auto cpu = sampleCpuExposure(scene.lights, CollisionWorld(scene.boxes), players[i]);
            if (std::abs(totals[i] - cpu.total()) > 0.018f) {
                std::fprintf(stderr, "Probe %zu at crate x %.1f: CPU %.3f GPU %.3f (spot %d moon %d)\n",
                             i, scene.boxes.front().transform.center.x, cpu.total(), totals[i],
                             scene.lights[0].enabled, scene.lights[1].enabled);
                throw std::runtime_error("M15 test failed: CPU and GPU disagree away from shadow edges");
            }
        }
        return totals;
    };

    const auto both = measure();
    scene.lights[1].enabled = false;
    const auto spotOnly = measure();
    scene.lights[0].enabled = false;
    scene.lights[1].enabled = true;
    const auto moonOnly = measure();
    if (both[0] > 0.005f || spotOnly[1] < 0.09f || moonOnly[1] < 0.09f ||
        std::abs(both[1] - (spotOnly[1] + moonOnly[1])) > 0.005f) {
        throw std::runtime_error("M15 test failed: overlapping lights did not add their unoccluded contributions");
    }
    scene.lights[0].enabled = true;

    // The crate changes lanes, leaves both volumes, then returns along the same path.
    constexpr std::array<float, 12> route{-2, -2, 2, 2, 22, 24, 24, 2, 2, -2, -2, -2};
    std::array<std::array<float, 2>, route.size()> uncached{};
    std::array<double, 2> timings{};
    std::array<int, 2> redraws{};
    for (int pass = 0; pass < 2; ++pass) {
        ++scene.generation;
        renderer_.setShadowCaching(pass == 1);
        for (std::size_t i = 0; i < route.size(); ++i) {
            scene.boxes.front().transform.center.x = route[i];
            const auto exposure = measure();
            const auto stats = renderer_.shadowStats();
            const auto milliseconds = renderer_.shadowGpuMilliseconds();
            if (!milliseconds) throw std::runtime_error("M15 test failed: GPU shadow timer result missing");
            timings[pass] += *milliseconds;
            redraws[pass] += stats.updated;
            if (pass == 0) {
                uncached[i] = exposure;
            } else {
                const bool movedShadow = i == 0 || i == 2 || i == 4 || i == 7 || i == 9;
                if (stats.updated != (movedShadow ? 2 : 0) || stats.reused != (movedShadow ? 0 : 2) ||
                    std::abs(exposure[0] - uncached[i][0]) > 0.001f ||
                    std::abs(exposure[1] - uncached[i][1]) > 0.001f) {
                    throw std::runtime_error("M15 test failed: cached shadows changed the replay result");
                }
            }
        }
    }
    if (uncached[2][0] < 0.18f || uncached[2][1] > 0.005f ||
        uncached[4][0] < 0.18f || uncached[4][1] < 0.18f) {
        throw std::runtime_error("M15 test failed: old shadows remained when the crate moved away");
    }
    std::printf("Mixed exposure %.3f = spotlight %.3f + moon %.3f; both old shadows cleared\n",
                both[1], spotOnly[1], moonOnly[1]);
    std::printf("Shadow replay (%zu frames): cache off %d redraws / %.3f ms, on %d redraws / %.3f ms GPU\n",
                route.size(), redraws[0], timings[0], redraws[1], timings[1]);
}

void Application::verifyMilestone16() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    InputActions top;
    top.toggleFixedCamera = true;
    advance(fixedStep, top);
    const auto brightness = [&] {
        int sum = 0;
        for (int x = width / 2 - width / 8; x < width / 2 + width / 8; x += 16) {
            for (int y = height / 2 - height / 8; y < height / 2 + height / 8; y += 16) {
                sum += readGreen(x, y);
            }
        }
        return sum;
    };
    drawFrame(width, height);
    const int exhibitionWithBeam = brightness();
    glFinish();
    InputActions toggle;
    toggle.toggleVolumetricLighting = true;
    advance(fixedStep, toggle);
    drawFrame(width, height);
    const int exhibitionWithoutBeam = brightness();
    const auto withBeam = playerExposure_.comparison();
    glFinish();
    drawFrame(width, height);
    const auto withoutBeam = playerExposure_.comparison();
    if (exhibitionWithBeam <= exhibitionWithoutBeam + 100 || !withBeam || !withoutBeam ||
        withBeam->gpu.exposures[0].points != withoutBeam->gpu.exposures[0].points) {
        throw std::runtime_error("M16 test failed: beam toggle must change the exhibition image without changing light probes");
    }

    auto scene = world_.snapshot();
    ++scene.generation;
    scene.boxes.clear();
    auto lamp = scene.lights[0];
    lamp.position = {0.0f, 2.0f, 0.0f};
    lamp.direction = {0.0f, 0.0f, 1.0f};
    lamp.innerAngle = 0.30f;
    lamp.outerAngle = 0.50f;
    scene.lights = {lamp};
    const CameraView side{{-6.0f, 2.0f, 4.0f}, {0.0f, 0.0f, 1.0f},
                          {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    const Transform player{{-20.0f, 0.7f, 0.0f}, {0.25f, 0.7f, 0.25f}};
    const auto beamAtCenter = [&] {
        const auto sample = [&](bool enabled) {
            renderer_.setVolumetricLighting(enabled);
            ++scene.frame;
            renderer_.pollLightProbes(scene);
            renderer_.drawLitScene(width, height, side, scene, player, false, {}, {}, {}, {});
            glFinish();
            return readGreen(width / 2, height / 2);
        };
        const int baseline = sample(false);
        return sample(true) - baseline;
    };
    const int clear = beamAtCenter();

    scene.boxes.push_back({ObjectId::Crate, {{0.0f, 2.0f, 2.0f}, {0.90f, 0.50f, 0.30f}}, 0.75f});
    const int crateShadow = beamAtCenter();
    scene.boxes.back().transform.center.x = 4.0f;
    const int crateMoved = beamAtCenter();

    // A wall spanning the cone blocks the lamp even when viewed from farther down the beam.
    scene.boxes = {{ObjectId::ThinWall, {{0.0f, 2.0f, 2.0f}, {4.0f, 3.0f, 0.10f}}, 0.60f}};
    const int wallShadow = beamAtCenter();
    // This wall faces the camera alone. Its mask isolates the camera depth check from the shadow map.
    scene.boxes = {{ObjectId::ThinWall, {{-3.5f, 2.0f, 4.0f}, {0.10f, 3.0f, 3.0f}}, 0.60f,
                    CollisionMask::None}};
    const int cameraDepth = beamAtCenter();
    scene.boxes.clear();
    scene.lights[0].position.z = 6.0f;
    const int lampMoved = beamAtCenter();
    scene.lights[0] = lamp;
    scene.lights[0].enabled = false;
    const int lampOff = beamAtCenter();

    scene.lights[0] = lamp;
    width /= 2;
    height /= 2;
    const int resized = beamAtCenter();
    std::printf("Beam green delta: clear %d, box %d, box moved %d, wall shadow %d, camera depth %d, "
                "lamp moved %d, lamp off %d, resized %d\n",
                clear, crateShadow, crateMoved, wallShadow, cameraDepth, lampMoved, lampOff, resized);
    if (clear < 15 || crateShadow > clear - 10 || std::abs(crateMoved - clear) > 2 ||
        wallShadow > 1 || cameraDepth > 1 || lampMoved > 1 || lampOff != 0 || std::abs(resized - clear) > 2) {
        throw std::runtime_error("M16 test failed: unexpected beam brightness after occlusion, movement or resize");
    }
}

void Application::verifyMilestone17() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    InputActions top;
    top.toggleFixedCamera = true;
    top.holdPatrol = true;
    advance(fixedStep, top);
    drawFrame(width, height);
    glFinish();
    drawFrame(width, height);
    const auto baseline = playerExposure_.comparison();
    if (!baseline) throw std::runtime_error("M17 test failed: missing initial gameplay probes");
    for (const auto effect : {&InputActions::toggleAmbientOcclusion, &InputActions::toggleBloom,
                              &InputActions::toggleToneMapping}) {
        InputActions input;
        input.*effect = true;
        advance(fixedStep, input);
        drawFrame(width, height);
        glFinish();
        drawFrame(width, height);
        const auto comparison = playerExposure_.comparison();
        if (!comparison || baseline->gpu.exposures[0].points != comparison->gpu.exposures[0].points ||
            baseline->cpu.points != comparison->cpu.points) {
            throw std::runtime_error("M17 test failed: a visual toggle changed gameplay light probes");
        }
    }

    auto scene = world_.snapshot();
    ++scene.generation;
    const auto moon = scene.lights[1];
    auto lamp = scene.lights[0];
    const Transform player{{-20.0f, 0.7f, 0.0f}, {0.25f, 0.7f, 0.25f}};
    const CameraView topView{{0.0f, 5.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                             {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};
    const CameraView frontView{{0.0f, 1.0f, 4.0f}, {1.0f, 0.0f, 0.0f},
                               {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}};
    const auto render = [&](const CameraView& view, PostEffects effects) {
        renderer_.setPostEffects(effects);
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width, height, view, scene, player, false, {}, {}, {}, {});
        glFinish();
    };
    const auto greenAtFloor = [&](float x, float z) {
        const float scale = height * 1.73f / 10.0f;
        return readGreen(width / 2 + static_cast<int>(x * scale), height / 2 - static_cast<int>(z * scale));
    };
    scene.boxes = {{ObjectId::Ground, {{0.0f, -0.15f, 0.0f}, {5.0f, 0.15f, 5.0f}}, 0.60f},
                   {ObjectId::DisplayBase, {{0.0f, 0.31f, 0.0f}, {0.7f, 0.31f, 0.7f}}, 0.60f}};
    scene.lights = {};
    render(topView, {false, false, true});
    const int contactWithout = greenAtFloor(0.86f, 0.04f);
    const int openWithout = greenAtFloor(2.5f, 0.0f);
    render(topView, {true, false, true});
    const int contactWith = greenAtFloor(0.86f, 0.04f);
    const int openWith = greenAtFloor(2.5f, 0.0f);
    if (contactWithout - contactWith < 4 || std::abs(openWithout - openWith) > 1) {
        std::fprintf(stderr, "Contact %d/%d, open %d/%d\n", contactWithout, contactWith, openWithout, openWith);
        throw std::runtime_error("M17 test failed: SSAO must darken the contact without dimming open floor");
    }

    scene.lights[1] = moon;
    render(topView, {false, false, true});
    const int moonOpen = greenAtFloor(2.5f, 0.0f);
    const int moonShadow = greenAtFloor(-0.49f * moon.direction.x / moon.direction.y,
                                         -0.49f * moon.direction.z / moon.direction.y);
    if (moonOpen - moonShadow < 10) {
        throw std::runtime_error("M17 test failed: moonlit floor and pillar shadow lack contrast");
    }

    lamp.position = {0.0f, 1.0f, -2.0f};
    scene.lights = {lamp};
    scene.boxes = {{ObjectId::LampHead, {{0.0f, 1.0f, -2.0f}, {0.32f, 0.18f, 0.20f}}, 0.75f}};
    const auto lampSamples = [&] {
        return std::array<int, 2>{readGreen(width / 2, height / 2), readGreen(width / 2 + 30, height / 2)};
    };
    renderer_.setVolumetricLighting(false);
    render(frontView, {false, false, true});
    const auto mapped = lampSamples();
    render(frontView, {false, true, true});
    const auto bloom = lampSamples();
    render(frontView, {false, false, false});
    const auto clipped = lampSamples();
    if (bloom[1] - mapped[1] < 4 || mapped[0] >= clipped[0] || clipped[0] < 250) {
        std::fprintf(stderr, "Lamp center %d/%d, halo %d/%d\n", mapped[0], clipped[0], mapped[1], bloom[1]);
        throw std::runtime_error("M17 test failed: bloom halo or highlight roll-off missing");
    }

    width = width / 2 + 1;
    height = height / 2 + 1;
    render(frontView, {});
    if (readGreen(width / 2, height / 2) < 220) {
        throw std::runtime_error("M17 test failed: HDR targets did not follow the render size");
    }

    lamp.position = {0.0f, 2.0f, 0.0f};
    lamp.direction = {0.0f, 0.0f, 1.0f};
    lamp.innerAngle = 0.30f;
    lamp.outerAngle = 0.50f;
    scene.lights = {lamp};
    scene.boxes.clear();
    const CameraView sideView{{-6.0f, 2.0f, 4.0f}, {0.0f, 0.0f, 1.0f},
                              {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    const auto beamDifference = [&] {
        renderer_.setVolumetricLighting(false);
        render(sideView, {true, false, true});
        const int baseline = readGreen(width / 2, height / 2);
        renderer_.setVolumetricLighting(true);
        render(sideView, {true, false, true});
        return readGreen(width / 2, height / 2) - baseline;
    };
    const int clearBeam = beamDifference();
    scene.boxes = {{ObjectId::ThinWall, {{-3.5f, 2.0f, 4.0f}, {0.10f, 3.0f, 3.0f}}, 0.60f,
                    CollisionMask::None}};
    if (clearBeam < 12 || std::abs(beamDifference()) > 1) {
        throw std::runtime_error("M17 test failed: the HDR beam ignored the opaque scene depth");
    }
    std::printf("SSAO contact %d -> %d (open %d -> %d); moon open/shadow %d/%d; bloom halo %d -> %d; "
                "lamp highlight clamp/tone map %d/%d. Gameplay probes identical.\n",
                contactWithout, contactWith, openWithout, openWith, moonOpen, moonShadow,
                mapped[1], bloom[1], clipped[0], mapped[0]);
}

void Application::distractLookoutForTest() {
    InputActions toss;
    toss.throwDecoy = true;
    toss.lookX = 245.0f;
    advance(fixedStep, toss);
    InputActions faceForward;
    faceForward.lookX = -toss.lookX;
    advance(fixedStep, faceForward);
    for (int i = 0; i < 90; ++i) {
        advance(fixedStep, {});
        if (std::any_of(guards_.begin(), guards_.end(), [](const GuardAI& guard) {
            return guard.id() == 103 && guard.investigatingDecoy();
        })) return;
    }
    throw std::runtime_error("Lookout did not investigate the thrown decoy");
}

// From the reception threshold, take the staff entrance to the release and retrace the route.
void Application::visitCaseSwitchForTest() {
    const auto walk = [&](float x, float forward, int ticks) {
        InputActions input;
        input.strafe = x;
        input.forward = forward;
        for (int i = 0; i < ticks; ++i) advance(fixedStep, input);
    };
    walk(1, 0, 263);
    walk(0, 1, 103);
    walk(-1, 0, 50);
    walk(0, 1, 122);
    walk(1, 0, 19);
    walk(0, 1, 76);
    InputActions perspective;
    perspective.togglePerspective = true;
    advance(fixedStep, perspective);
    if (!currentView(playerTransform()).hidePlayer) throw std::runtime_error("Workshop first-person view unavailable");
    advance(fixedStep, perspective);
    InputActions use;
    use.interact = true;
    advance(fixedStep, use);
    if (!caseOpen_ || caseLiftProgress_ >= 1.0f) {
        const Vec3 feet = player_.position();
        std::fprintf(stderr, "Release failed at %.2f %.2f, state %d\n",feet.x,feet.z,int(session_.state()));
        throw std::runtime_error("Workshop release failed to lift display cover");
    }
    walk(0, -1, 76);
    if (world_.transform(ObjectId::DisplayGlass).center.y < 3.0f) {
        throw std::runtime_error("Display cover did not complete its lift");
    }
    walk(-1, 0, 19);
    walk(0, -1, 122);
    walk(1, 0, 50);
    walk(0, -1, 103);
    walk(-1, 0, 263);
}

void Application::verifyMilestone24() {
    const auto lamp = world_.light().position;
    const Vec3 feet{lamp.x + 0.80f, 0.0f, lamp.z + 3.15f};
    player_.spawn(feet, 0.0f);
    camera_.face(std::atan2(lamp.x - feet.x, feet.z - lamp.z));
    InputActions aim;
    aim.togglePerspective = true;
    const auto body = playerTransform();
    const float eyeY = body.center.y + body.halfSize.y - 0.10f;
    const float pitch = -std::atan2(lamp.y - eyeY, std::hypot(lamp.x - feet.x, lamp.z - feet.z));
    aim.lookY = (pitch - 0.22f) / 0.003f;
    advance(fixedStep, aim);
    if (!aimedLamp()) throw std::runtime_error("M24 aim did not acquire the main lamp");

    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto capture = [&](const char* filename) {
        drawFrame(width, height);
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width)*height*4);
        glReadPixels(0,0,width,height,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        saveFrame(filename, width, height, pixels);
        return pixels;
    };

    InputActions toggle;
    toggle.toggleLight = true;
    advance(fixedStep, toggle);
    if (world_.light().enabled || world_.lampBroken()) throw std::runtime_error("M24 L damaged the intact lamp");
    advance(fixedStep, toggle);
    if (!world_.light().enabled) throw std::runtime_error("M24 intact lamp did not relight");
    const auto before = capture("m24-lamp-before.bmp");

    InputActions toss;
    toss.throwDecoy = true;
    advance(fixedStep, toss);
    if (world_.lampBroken()) throw std::runtime_error("M24 lamp broke before impact");
    for (int i = 0; i < 90 && !world_.lampBroken(); ++i) advance(fixedStep, {});
    if (world_.light().enabled || !world_.lampBroken())
        throw std::runtime_error("M24 bell did not break the lamp on contact");
    const auto count = [&](ParticleKind kind) {
        return std::count_if(particles_.active().begin(), particles_.active().end(),
                             [kind](const EventParticle& p) { return p.kind == kind; });
    };
    if (count(ParticleKind::Glass) != 15 || count(ParticleKind::Spark) != 15 ||
        count(ParticleKind::Ring) != 1) throw std::runtime_error("M24 impact did not emit the expected particles");

    advance(fixedStep, toggle);
    if (world_.light().enabled) throw std::runtime_error("M24 L relit the broken lamp");
    for (int i = 0; i < 6; ++i) advance(fixedStep, {});
    const auto burst = capture("m24-shatter.bmp");
    for (int i = 0; i < 155; ++i) advance(fixedStep, {});
    if (!particles_.active().empty()) throw std::runtime_error("M24 particles were not reclaimed");
    const auto after = capture("m24-lamp-broken.bmp");
    int burstPixels = 0;
    int darkenedPixels = 0;
    for (std::size_t i = 0; i < before.size(); i += 4) {
        if (burst[i+1] > after[i+1] + 20) ++burstPixels;
        if (before[i+1] > after[i+1] + 20) ++darkenedPixels;
    }
    std::printf("Lamp impact: %d bright burst pixels, %d darkened pixels.\n", burstPixels, darkenedPixels);
    if (burstPixels < 30 || darkenedPixels < 100)
        throw std::runtime_error("M24 rendered burst or lamp shutoff was not visible");

    particles_.impact(feet);
    InputActions restart;
    restart.resetScene = true;
    advance(fixedStep, restart);
    if (!world_.light().enabled || world_.lampBroken() || !particles_.active().empty() || noises_.decoyPosition())
        throw std::runtime_error("M24 restart did not restore the lamp and clear effects");

    // A solid obstacle wins over the aimed lamp even on the assisted path.
    NoiseActions blocked;
    SceneBoxes boxes = world_.boxes();
    boxes.push_back({ObjectId::Crate, {{feet.x,1.7f,feet.z-0.52f},{0.65f,1.7f,0.10f}},1.0f});
    const CollisionWorld collision(boxes);
    blocked.throwDecoy(feet, {0,0,-1}, lamp);
    std::optional<DecoyImpact> hit;
    for (int i = 0; i < 90 && !hit; ++i) hit = blocked.stepDecoy(fixedStep, collision);
    if (!hit || hit->object != ObjectId::Crate || world_.breakLight(hit->object))
        throw std::runtime_error("M24 aimed bell passed through cover");
}

void Application::verifyMilestone23() {
    auto scene = world_.snapshot();
    addMonitorLights(scene.lights);
    addFlashlights(scene.lights);
    const Vec3 belowSkylight{-2.35f, 3.8f, -4.65f};
    const Vec3 aboveSkylight{-2.35f, 4.9f, -4.65f};
    if (!collision_.castSegment(belowSkylight, aboveSkylight, CollisionMask::Camera) ||
        collision_.castSegment(belowSkylight, aboveSkylight, CollisionMask::Light)) {
        throw std::runtime_error("Gallery skylight must stop the camera and transmit light");
    }
    const Vec3 moonDirection = scene.lights[1].direction;
    const auto moonBlocked = [&](Vec3 point) {
        const Vec3 sky{point.x - 15.0f * moonDirection.x, point.y - 15.0f * moonDirection.y,
                       point.z - 15.0f * moonDirection.z};
        return collision_.castSegment(point, sky, CollisionMask::Light).has_value();
    };
    if (moonBlocked({5.3f, 0.06f, -5.65f}) || !moonBlocked({4.4f, 1.4f, -1.5f}) ||
        !collision_.castSegment({10.5f, 2.7f, -3.4f}, {10.5f, 4.1f, -3.4f}, CollisionMask::Light)) {
        throw std::runtime_error("Museum roof failed to separate the moonlit opening from the ceilings");
    }
    if (collision_.castSegment({3.3f, 1.2f, -7.2f}, {3.3f, 1.2f, -8.4f}, CollisionMask::Solid, 0.25f) ||
        !collision_.castSegment({3.3f, 2.7f, -7.2f}, {3.3f, 2.7f, -8.4f}, CollisionMask::Solid)) {
        throw std::runtime_error("Loading doorway lost its clear passage or header");
    }
    ThirdPersonCamera loadingCamera;
    loadingCamera.face(1.5708f);
    const Vec3 loadingTarget{6.2f, 0.95f, -8.65f};
    const auto shallow = loadingCamera.view(loadingTarget, collision_);
    loadingCamera.orbit(0.0f, 310.0f);
    const auto steep = loadingCamera.view(loadingTarget, collision_);
    if (shallow.eye.y >= 2.95f || steep.eye.y >= 2.95f ||
        steep.forward.y >= shallow.forward.y - 0.4f ||
        std::hypot(steep.eye.x - loadingTarget.x, steep.eye.y - loadingTarget.y) < 1.0f) {
        throw std::runtime_error("Loading ceiling clipped or locked the third-person camera");
    }
    if (collision_.castSegment({0.0f,1.2f,7.6f}, {0.0f,1.2f,5.3f}, CollisionMask::Solid, 0.25f) ||
        !collision_.castSegment({0.0f,2.55f,7.6f}, {0.0f,2.55f,5.3f}, CollisionMask::Light)) {
        throw std::runtime_error("Entrance reveal blocked the walkway or leaked light through its lintel");
    }
    const Vec3 releaseEye{11.6f,1.30f,-9.65f};
    const Vec3 closedCover{4.4f,1.25f,-4.8f};
    const Vec3 raisedCover{4.4f,3.45f,-4.8f};
    const auto inspectionPane = collision_.castSegment(releaseEye, closedCover, CollisionMask::Solid);
    if (!inspectionPane || inspectionPane->object != static_cast<ObjectId>(899) ||
        collision_.castSegment(releaseEye, closedCover, CollisionMask::Sight) ||
        collision_.castSegment(releaseEye, raisedCover, CollisionMask::Sight)) {
        throw std::runtime_error("Case release sightline is obscured or its window is passable");
    }
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const Transform hidden{{-30,1,0},{0.25f,0.7f,0.22f}};
    const auto frame = [&](Vec3 eye, float yaw, float pitch, const char* filename,
                           std::optional<DecoyPose> decoy = {}) {
        const float c = std::cos(yaw), s = std::sin(yaw), h = std::cos(pitch), v = std::sin(pitch);
        const CameraView view{eye,{c,0,s},{-s*v,h,c*v},{s*h,v,-c*h}};
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width,height,view,scene,hidden,false,guards_,decoy,
                               world_.transform(world_.definition().objective),{},sceneOverlay(scene,hidden));
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width)*height*4);
        glReadPixels(0,0,width,height,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        if (filename) saveFrame(filename,width,height,pixels);
        return pixels;
    };
    NoiseActions toss;
    toss.throwDecoy({0,0,13.6f},{0,0,-1});
    for (int i=0; i<90 && !toss.stepDecoy(fixedStep,collision_); ++i) {}
    if (const auto bell = toss.decoyPose()) {
        const auto center = bell->center;
        frame({center.x-0.88f,center.y+0.56f,center.z-0.32f},1.92f,-0.54f,
              "brass-bell.bmp",bell);
    }
    frame({2.52f,1.56f,2.6f},0.53f,0.14f,"monitor-mount.bmp");
    frame({-4.85f,1.24f,-2.78f},-2.95f,-0.06f,"guard-flashlight.bmp");
    frame({3.9f,1.50f,-1.3f},0.05f,-0.09f,"m23-gallery.bmp");
    frame({10.0f,1.55f,0.75f},0.56f,-0.07f,"m23-workshop.bmp");
    frame({6.65f,1.55f,-8.50f},-1.15f,-0.095f,"m23-loading.bmp");
    frame({-1.5f,1.55f,0.5f},0.05f,0.56f,"gallery-skylight.bmp");
    frame({10.0f,1.55f,0.75f},0.64f,0.28f,"workshop-ceiling.bmp");
    frame({5.8f,1.55f,-9.3f},-1.57f,0.12f,"loading-ceiling.bmp");
    frame({-0.42f,1.40f,9.15f},0.19f,-0.09f,"reception-approach.bmp");
    frame({0.52f,1.35f,4.65f},-2.89f,-0.12f,"reception-return.bmp");
    frame({3.62f,1.44f,5.85f},-0.02f,-0.085f,"security-station.bmp");
    frame({2.20f,1.47f,-8.66f},-1.09f,-0.52f,"freight-lane.bmp");
    const auto cover = std::find_if(scene.boxes.begin(), scene.boxes.end(),
        [](const SceneBox& box) { return box.id == ObjectId::DisplayGlass; });
    if (cover == scene.boxes.end()) throw std::runtime_error("Missing exhibit cover");
    const auto closed = frame(releaseEye,-2.16f,0.12f,"case-inspection-closed.bmp");
    cover->transform.center.y = raisedCover.y;
    const auto opened = frame(releaseEye,-2.16f,0.12f,"case-inspection-open.bmp");
    cover->transform.center.y = closedCover.y;
    int coverPixels = 0;
    for (int y = height / 3; y < height * 2 / 3; ++y) {
        for (int x = width / 3; x < width * 2 / 3; ++x) {
            const int i = (y * width + x) * 4;
            if (std::abs(closed[i + 2] - opened[i + 2]) > 12) ++coverPixels;
        }
    }
    if (coverPixels < 100) throw std::runtime_error("Display cover movement is not visible from the release");
    const Vec3 overlook{9.75f,1.52f,-9.27f};
    const auto before = frame(overlook,-1.50f,-0.08f,"m23-overlook.bmp");
    const auto crate = std::find_if(scene.boxes.begin(),scene.boxes.end(),
        [](const SceneBox& box) { return box.id == static_cast<ObjectId>(54); });
    if (crate == scene.boxes.end()) throw std::runtime_error("Missing extraction cover");
    crate->transform.center.x = -3.6f;
    const auto after = frame(overlook,-1.50f,-0.08f,nullptr);
    int changed = 0;
    for (int y=height/3; y<2*height/3; ++y) for (int x=width/3; x<2*width/3; ++x) {
        const int i=(y*width+x)*4;
        if (std::abs(after[i+2]-before[i+2]) > 12) ++changed;
    }
    std::printf("Workshop overlook: %d changed cover pixels.\n",changed);
    if (changed < 150) throw std::runtime_error("Extraction crate not visible through workshop window");
}

void Application::verifyMilestone22() {
    auto scene = world_.snapshot();
    const auto base = world_.transform(world_.definition().objective);
    const auto p = base.center;
    const CameraView view{{p.x, p.y + base.halfSize.y + 0.37f, p.z + 1.85f},
                          {1,0,0}, {0,1,0}, {0,0,-1}};
    const Transform hidden{{-25,1,0},{0.25f,0.7f,0.22f}};
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto capture = [&](bool masks, bool reflections, bool showExhibit, const char* filename) {
        renderer_.setGalleryComparison(masks, reflections);
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width, height, view, scene, hidden, false, {}, {},
                               showExhibit ? std::optional<Transform>{base} : std::nullopt, {});
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
        glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());
        if (filename) {
            saveFrame(filename, width, height, pixels);
        }
        return pixels;
    };
    const auto full = capture(true, true, true, "m22-gallery.bmp");
    const auto uniform = capture(false, true, true, "m22-no-mask.bmp");
    const auto unreflected = capture(true, false, true, "m22-no-reflection.bmp");
    const auto empty = capture(true, true, false, nullptr);
    const auto changed = [&](const auto& other, int threshold) {
        int count = 0;
        for (int y = height / 2 - height / 6; y < height / 2 + height / 6; ++y) {
            for (int x = width / 2 - height / 5; x < width / 2 + height / 5; ++x) {
                const int offset = (y * width + x) * 4;
                int delta = 0;
                for (int c = 0; c < 3; ++c) delta += std::abs(full[offset+c] - other[offset+c]);
                if (delta > threshold) ++count;
            }
        }
        return count;
    };
    const int masks = changed(uniform, 4);
    const int reflection = changed(unreflected, 8);
    const int visible = changed(empty, 36);
    std::printf("Gallery changed pixels: roughness %d, reflection %d, exhibit through glass %d.\n",
                masks, reflection, visible);
    if (masks < 50 || reflection < 200 || visible < 200)
        throw std::runtime_error("M22 gallery surface or glass comparison failed");
}

void Application::verifyMilestone20() {
    auto scene = world_.snapshot();
    // Isolate the real museum moon, casters and wall lamp from the moving patrols.
    scene.lights[0].enabled = false;
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const CameraView top{{-2.4f, 6.0f, 4.0f}, {1,0,0}, {0,0,-1}, {0,-1,0}};
    const Transform hidden{{-25,1,0},{0.25f,0.7f,0.22f}};
    const auto render = [&](const CameraView& view) {
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width, height, view, scene, hidden, false, {}, {},
                               world_.transform(world_.definition().objective), {});
        glFinish();
    };
    const auto sample = [&](float x, float y, float z) {
        const float scale = height * 1.73f / (2.0f * (top.eye.y - y));
        std::array<unsigned char,4> pixel{};
        glReadPixels(width/2 + int((x-top.eye.x)*scale), height/2 - int((z-top.eye.z)*scale),
                     1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel.data());
        return pixel;
    };
    renderer_.setWallLamp(false);
    render(top);
    const int moonlit = sample(-1.45f,0,3.51f)[2];
    const int mullion = sample(-1.45f,0,4.04f)[2];
    const int stone = sample(-2.1f,1.1f,2.6f)[0];
    renderer_.setWallLamp(true);
    render(top);
    const int warmStone = sample(-2.1f,1.1f,2.6f)[0];
    std::printf("Reception floor blue: pane %d, mullion %d. Desk red: %d -> %d.\n",
                moonlit, mullion, stone, warmStone);
    if (moonlit < mullion + 8 || warmStone < stone + 12)
        throw std::runtime_error("M20 reception lighting contrast failed");
    const std::array<Transform,2> players{{
        {{-2.85f,0.70f,3.78f},{0.25f,0.70f,0.22f}},
        {{-2.85f,0.70f,6.10f},{0.25f,0.70f,0.22f}}
    }};
    const auto probes = [&] {
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        if (!renderer_.captureLightProbes(scene,players.data(),2)) throw std::runtime_error("M20 missing probe slot");
        glFinish();
        ++scene.frame;
        const auto result = renderer_.pollLightProbes(scene);
        if (!result || result->count != 2) throw std::runtime_error("M20 missing reception probes");
        return result->exposures;
    };
    const auto warm = probes();
    renderer_.setWallLamp(false);
    const auto cool = probes();
    std::array<float,2> alerts{};
    for (std::size_t i=0; i<players.size(); ++i) {
        const auto cpu = sampleCpuExposure(scene.lights,collision_,players[i]);
        const auto gpu = cool[i];
        std::printf("Position %zu CPU %.2f %.2f %.2f, GPU %.2f %.2f %.2f\n",i,
            cpu.points[0],cpu.points[1],cpu.points[2],gpu.points[0],gpu.points[1],gpu.points[2]);
        for (std::size_t j=0; j<3; ++j) {
            if (std::abs(cpu.points[j]-gpu.points[j]) > 0.02f || warm[i].points[j] != gpu.points[j])
                throw std::runtime_error("M20 window visibility probes disagree");
        }
        const Vec3 p = players[i].center;
        GuardAI guard({999, {{p.x+2.55f,0,p.z},{p.x,0,p.z}}, {}});
        guard.step(0.5f,players[i],gpu.total(),collision_,true);
        alerts[i] = guard.alert();
    }
    if (cool[0].total() < cool[1].total()+0.05f || alerts[0] <= alerts[1])
        throw std::runtime_error("M20 reception shadow did not reduce guard detection");
}

void Application::verifyMilestone19() {
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    InputActions interact;
    interact.interact = true;
    const auto walk = [&](float x, float forward, int ticks) {
        InputActions input;
        input.strafe = x;
        input.forward = forward;
        for (int i = 0; i < ticks; ++i) advance(fixedStep, input);
    };
    const auto checkpoint = [&](float x, float z, const char* name) {
        const Vec3 feet = player_.position();
        if (!session_.playing() || std::hypot(feet.x - x, feet.z - z) > 0.07f) {
            std::fprintf(stderr, "%s: player at %.2f, %.2f, state %d\n", name, feet.x, feet.z,
                         static_cast<int>(session_.state()));
            throw std::runtime_error("M19 workshop traversal failed");
        }
    };
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    walk(0, 1, 136);
    drawFrame(width, height);
    checkpoint(0, 5.2f, "reception");
    const Vec3 eye{0, 1.22f, 5.2f};
    const Vec3 vase{4.4f, 1.1f, -4.8f};
    if (collision_.castSegment(eye, vase, CollisionMask::Sight, 0, ObjectId::DisplayBase) ||
        !collision_.castSegment({11,1.35f,-9.5f},{5,1.35f,-9.5f}, CollisionMask::Solid) ||
        collision_.castSegment({11,1.35f,-9.5f},{5,1.35f,-9.5f}, CollisionMask::Sight)) {
        throw std::runtime_error("M19 exhibit sightline or loading overlook window failed");
    }
    if (!collision_.castSegment({9,1.25f,-6},{6,1.25f,-6},CollisionMask::Solid)) {
        throw std::runtime_error("Workshop side door must be sealed");
    }
    walk(1, 0, 67);
    advance(fixedStep, interact);
    if (monitors_.front().active()) throw std::runtime_error("Monitor switch required a decoy");
    walk(0, 1, 104);
    walk(1, 0, 21);
    walk(0, 1, 70);
    checkpoint(4.4f, -3.5f, "locked exhibit");
    advance(fixedStep, interact);
    if (session_.carrying()) throw std::runtime_error("Closed display allowed collection");
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    walk(0, 1, 136);
    visitCaseSwitchForTest();
    checkpoint(0,5.2f,"reception return");
    distractLookoutForTest();
    walk(1,0,67);
    advance(fixedStep, interact);
    walk(0,1,104);
    walk(1,0,21);
    walk(0,1,70);
    advance(fixedStep, interact);
    if (!session_.carrying()) throw std::runtime_error("Released exhibit could not be collected");
    walk(-1, 0, 22);
    walk(0, 1, 103);
    advance(fixedStep, interact);
    if (grab_.held() != static_cast<ObjectId>(54)) throw std::runtime_error("M19 cover unavailable");
    walk(-1, 0, 230);
    advance(fixedStep, interact);
    walk(-1, 0, 22);
    if (session_.state() != SessionState::Escaped) throw std::runtime_error("M19 extraction failed");
    advance(fixedStep,start);
    if (caseOpen_ || world_.transform(ObjectId::DisplayGlass).center.y > 2.0f) throw std::runtime_error("Display failed to relock");
}

void Application::verifyMilestone18() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    InputActions hold;
    hold.holdPatrol = true;
    advance(fixedStep, hold);
    drawFrame(width, height);
    glFinish();
    drawFrame(width, height);
    const auto baseline = playerExposure_.comparison();
    InputActions compare;
    compare.toggleNormalMaps = true;
    compare.toggleRoughnessOverride = true;
    advance(fixedStep, compare);
    drawFrame(width, height);
    glFinish();
    drawFrame(width, height);
    const auto compared = playerExposure_.comparison();
    if (!baseline || !compared || baseline->cpu.points != compared->cpu.points ||
        baseline->gpu.exposures[0].points != compared->gpu.exposures[0].points) {
        throw std::runtime_error("M18 test failed: material comparison changed gameplay exposure");
    }
    advance(fixedStep, compare);

    SceneSnapshot scene = world_.snapshot();
    ++scene.generation;
    SceneLight lamp;
    lamp.position = {0.0f, 3.5f, 0.0f};
    lamp.direction = {0.0f, -1.0f, 0.0f};
    lamp.innerAngle = 0.47f;
    lamp.outerAngle = 0.71f;
    lamp.range = 12.0f;
    lamp.intensity = 4.0f;
    lamp.enabled = true;
    scene.lights = {lamp};
    scene.boxes = {
        {ObjectId::Ground, {{-0.90f,-0.15f,0}, {0.89f,0.15f,1.8f}}, 1.0f, CollisionMask::Opaque,
         1.0f, MeshKind::Box, MaterialKind::Marble},
        {ObjectId::ThinWall, {{0.90f,-0.15f,0}, {0.89f,0.15f,1.8f}}, 1.0f, CollisionMask::Opaque,
         1.0f, MeshKind::Box, MaterialKind::Brass},
        {ObjectId::DisplayBase, {{-1.25f,0.30f,-0.85f}, {0.24f,0.30f,0.24f}}, 1.0f, CollisionMask::None,
         1.0f, MeshKind::Column, MaterialKind::Limestone},
        {ObjectId::Crate, {{-1.25f,0.30f,0.85f}, {0.24f,0.30f,0.24f}}, 1.0f, CollisionMask::None,
         1.0f, MeshKind::Column, MaterialKind::Limestone},
    };
    const CameraView view{{0.0f, 4.6f, 0.0f}, {1.0f, 0.0f, 0.0f},
                          {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};
    const Transform player{{-20.0f, 0.7f, 0.0f}, {0.25f, 0.7f, 0.25f}};
    renderer_.setVolumetricLighting(false);
    renderer_.setPostEffects({false, false, true});
    const auto capture = [&](bool normals, bool uniformRoughness) {
        renderer_.setMaterialComparison(normals, uniformRoughness);
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width, height, view, scene, player, false, {}, {}, {}, {});
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        return pixels;
    };
    const auto authored = capture(true, false);
    const auto flat = capture(false, false);
    const auto matte = capture(false, true);
    int marbleChanged = 0;
    int brassChanged = 0;
    for (int y = height / 2 - 65; y < height / 2 + 65; ++y) {
        for (int x = width / 2 - 145; x < width / 2 + 145; ++x) {
            const std::size_t p = (static_cast<std::size_t>(y) * width + x) * 4;
            if (x < width / 2) {
                marbleChanged += std::abs(static_cast<int>(authored[p + 1]) - flat[p + 1]) >= 4;
            } else {
                brassChanged += std::abs(static_cast<int>(flat[p]) - matte[p]) >= 4;
            }
        }
    }
    std::printf("Material comparison pixels: marble normal map %d, brass roughness %d.\n",
                marbleChanged, brassChanged);
    if (marbleChanged < 120 || brassChanged < 120) {
        throw std::runtime_error("M18 test failed: normal mapping or roughness did not change the rendered surface");
    }

    CharacterMotion motion;
    for (int tick = 0; tick < 18; ++tick) motion.step(0.042f, false, static_cast<float>(fixedStep));
    const auto walking = motion.pose();
    motion.step(0.0f, true, static_cast<float>(fixedStep));
    const auto blend = motion.pose();
    for (int tick = 0; tick < 42; ++tick) motion.step(0.0f, true, static_cast<float>(fixedStep));
    const auto crouched = motion.pose();
    const auto up = characterParts({}, 0.0f, 1.4f, walking, false);
    const auto down = characterParts({}, 0.0f, 1.4f, crouched, false);
    if (walking.stride < 0.70f || blend.crouch <= 0.0f || blend.crouch >= 0.40f ||
        crouched.crouch < 0.95f || crouched.stride > 0.02f ||
        up[3].transform.center.y - down[3].transform.center.y < 0.30f ||
        std::abs(up[5].pitch - up[10].pitch) < 0.10f) {
        throw std::runtime_error("M18 test failed: gait and crouch were not continuously articulated");
    }
    std::printf("Walking stride %.2f, first crouch blend %.2f, settled crouch %.2f. Gameplay probes identical.\n",
                walking.stride, blend.crouch, crouched.crouch);
}

}

#include "Application.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace umbra {
namespace {
constexpr double fixedStep = 1.0 / 60.0;
constexpr double maxFrameTime = 0.25;
constexpr CameraView fixedSceneView{{0.0f, 10.0f, -2.0f}, {1.0f, 0.0f, 0.0f},
                                    {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};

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

Application::Application(RunMode mode)
    : mode_(mode), window_(mode != RunMode::Interactive), renderer_(assetDirectory()) {}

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

    Input input(window);
    double lastTime = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        const InputActions actions = input.sample();
        if (actions.quit || glfwWindowShouldClose(window)) {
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
        lastTime = now;
        drawFrame(width, height);
        updateExposureTitle(now);
        glfwSwapBuffers(window);
    }
}

void Application::advance(double elapsed, const InputActions& actions) {
    moveCratePending_ = moveCratePending_ != actions.moveCrate;
    resetScenePending_ = resetScenePending_ || actions.resetScene;
    toggleLightPending_ = toggleLightPending_ != actions.toggleLight;
    fixedCamera_ = fixedCamera_ != actions.toggleFixedCamera;
    showShadowDepth_ = showShadowDepth_ != actions.toggleShadowDepth;
    if (actions.toggleExposure) {
        showExposure_ = !showExposure_;
        nextExposureTitleUpdate_ = 0.0;
        if (!showExposure_) {
            glfwSetWindowTitle(window_.handle(), "Umbra Gap");
        }
    }
    camera_.orbit(actions.lookX, actions.lookY);

    accumulator_ += std::min(elapsed, maxFrameTime);
    // Allow for roundoff when frame intervals add up to an exact simulation step.
    while (accumulator_ + 1e-9 >= fixedStep) {
        if (resetScenePending_) {
            world_.reset();
            latestExposure_.reset();
            nextExposureTitleUpdate_ = 0.0;
            player_ = {};
            camera_ = {};
            accumulator_ = 0.0;
            resetScenePending_ = false;
            moveCratePending_ = false;
            toggleLightPending_ = false;
            fixedCamera_ = false;
            showShadowDepth_ = false;
            break;
        }
        if (moveCratePending_) {
            Transform crate = world_.transform(ObjectId::Crate);
            crate.center.x = -crate.center.x;
            world_.setTransform(ObjectId::Crate, crate);
            moveCratePending_ = false;
        }
        if (toggleLightPending_) {
            world_.toggleLight();
            toggleLightPending_ = false;
        }
        const Vec3 heading = camera_.horizontalForward();
        const Vec3 direction{
            heading.x * actions.forward - heading.z * actions.strafe,
            0.0f,
            heading.z * actions.forward + heading.x * actions.strafe
        };
        player_.step(direction, actions.sprint, actions.crouch, static_cast<float>(fixedStep));
        accumulator_ = std::max(0.0, accumulator_ - fixedStep);
    }
}

void Application::drawFrame(int width, int height, bool useLighting) {
    const Vec3 feet = player_.position();
    const CameraView view = fixedCamera_ ? fixedSceneView :
        camera_.view({feet.x, feet.y + 0.8f, feet.z});
    const float halfHeight = player_.crouching() ? 0.40f : 0.70f;
    const Transform player{{feet.x, feet.y + halfHeight, feet.z},
                           {0.34f, halfHeight, 0.29f}, player_.yaw()};
    const SceneSnapshot scene = world_.snapshot();
    if (useLighting) {
        const auto ready = renderer_.pollLightProbes(scene);
        if (ready && (!latestExposure_ || ready->frame > latestExposure_->frame)) {
            latestExposure_ = ready;
        }
        renderer_.drawLitScene(width, height, view, scene, player, showShadowDepth_);
        return;
    }
    renderer_.beginFrame(width, height, view);
    renderer_.drawScene(scene);
    renderer_.drawBox(player.center, player.halfSize, player.yaw);
}

void Application::updateExposureTitle(double now) {
    if (!showExposure_ || now < nextExposureTitleUpdate_) {
        return;
    }

    char title[192] = "Umbra Gap | Exposure pending";
    if (latestExposure_) {
        const auto& result = *latestExposure_;
        const auto& exposure = result.exposures.front();
        std::snprintf(title, sizeof(title),
                      "Umbra Gap | Head %.2f  Torso %.2f  Feet %.2f  Total %.2f | Frame %llu  Scene %llu  Delay %llu",
                      exposure.points[0], exposure.points[1], exposure.points[2], exposure.total(),
                      static_cast<unsigned long long>(result.frame),
                      static_cast<unsigned long long>(result.generation),
                      static_cast<unsigned long long>(result.latencyFrames));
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
        renderer_.drawScene(scene);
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
    if (world_.snapshot().light.position.y != lamp.center.y) {
        throw std::runtime_error("Scene test failed: light did not follow its source object");
    }

    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    const SceneSnapshot restored = world_.snapshot();
    if (restored.frame <= moved.frame || restored.generation != initial.generation + 1 ||
        crateIn(restored).transform.center.x != crateIn(initial).transform.center.x ||
        restored.light.source != initial.light.source ||
        restored.light.position.y != initial.light.position.y) {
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
    scene.light.direction = {0.0f, -0.45f, -0.89f};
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
    if (!latestExposure_ || latestExposure_->generation != restarted.generation ||
        latestExposure_->frame != restarted.frame + 1 || latestExposure_->count != 1) {
        throw std::runtime_error("Light probe test failed: gameplay did not receive a new-scene result");
    }
    std::printf("Scene reset discarded both pending results; new result arrived after %llu frame\n",
                static_cast<unsigned long long>(latestExposure_->latencyFrames));
}
}

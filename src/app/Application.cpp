#include "Application.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace umbra {
namespace {
constexpr double fixedStep = 1.0 / 60.0;
constexpr double maxFrameTime = 0.25;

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
        glfwSwapBuffers(window);
    }
}

void Application::advance(double elapsed, const InputActions& actions) {
    camera_.orbit(actions.lookX, actions.lookY);
    const Vec3 heading = camera_.horizontalForward();
    const Vec3 direction{
        heading.x * actions.forward - heading.z * actions.strafe,
        0.0f,
        heading.z * actions.forward + heading.x * actions.strafe
    };

    accumulator_ += std::min(elapsed, maxFrameTime);
    // Allow for roundoff when frame intervals add up to an exact simulation step.
    while (accumulator_ + 1e-9 >= fixedStep) {
        player_.step(direction, actions.sprint, actions.crouch, static_cast<float>(fixedStep));
        accumulator_ = std::max(0.0, accumulator_ - fixedStep);
    }
}

void Application::drawFrame(int width, int height) const {
    const Vec3 feet = player_.position();
    renderer_.beginFrame(width, height, camera_.view({feet.x, feet.y + 0.8f, feet.z}));

    for (int row = -4; row <= 4; ++row) {
        for (int column = -4; column <= 4; ++column) {
            const float brightness = row == 0 || column == 0 ? 0.7f : 0.43f;
            renderer_.drawBox({column * 2.5f, -0.03f, row * 2.5f},
                              {0.14f, 0.03f, 0.14f}, 0.0f, brightness);
        }
    }

    const float halfHeight = player_.crouching() ? 0.40f : 0.70f;
    renderer_.drawBox({feet.x, feet.y + halfHeight, feet.z}, {0.34f, halfHeight, 0.29f},
                      player_.yaw());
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
            drawFrame(width, height);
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
    drawFrame(width, height);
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
}

#pragma once

#include "Input.hpp"
#include "ThirdPersonCamera.hpp"
#include "Window.hpp"
#include "../gameplay/PlayerController.hpp"
#include "../render/Renderer.hpp"

namespace umbra {
enum class RunMode { Interactive, SmokeTest, Milestone2Test };

class Application {
public:
    explicit Application(RunMode mode);
    void run();

private:
    void advance(double elapsed, const InputActions& actions);
    void drawFrame(int width, int height) const;
    void drawTestCube(int width, int height) const;
    void verifyMilestone2();

    RunMode mode_;
    Window window_;
    Renderer renderer_;
    ThirdPersonCamera camera_;
    PlayerController player_;
    double accumulator_ = 0.0;
};
}

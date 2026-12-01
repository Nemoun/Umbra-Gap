#pragma once

struct GLFWwindow;

namespace umbra {
struct InputActions {
    float strafe = 0.0f;
    float forward = 0.0f;
    float lookX = 0.0f;
    float lookY = 0.0f;
    bool sprint = false;
    bool crouch = false;
    bool quit = false;
    bool moveCrate = false;
    bool interact = false;
    bool throwDecoy = false;
    bool resetScene = false;
    bool switchLevel = false;
    bool holdPatrol = false;
    bool toggleLight = false;
    bool toggleFixedCamera = false;
    bool toggleShadowDepth = false;
    bool toggleExposure = false;
};

class Input {
public:
    explicit Input(GLFWwindow* window);
    InputActions sample();

private:
    GLFWwindow* window_;
    double cursorX_ = 0.0;
    double cursorY_ = 0.0;
    bool hasCursorSample_ = false;
    bool moveCrateHeld_ = false;
    bool interactHeld_ = false;
    bool throwDecoyHeld_ = false;
    bool resetSceneHeld_ = false;
    bool switchLevelHeld_ = false;
    bool holdPatrolHeld_ = false;
    bool toggleLightHeld_ = false;
    bool toggleFixedCameraHeld_ = false;
    bool toggleShadowDepthHeld_ = false;
    bool toggleExposureHeld_ = false;
};
}

#include "Input.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace umbra {
Input::Input(GLFWwindow* window) : window_(window) {}

void Input::captureCursor(bool captured) {
    if (cursorCaptured_ != captured) {
        glfwSetInputMode(window_, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        cursorCaptured_ = captured;
        hasCursorSample_ = false;
    }
}

InputActions Input::sample() {
    if (!glfwGetWindowAttrib(window_, GLFW_FOCUSED) ||
        glfwGetWindowAttrib(window_, GLFW_ICONIFIED)) {
        hasCursorSample_ = false;
        return {};
    }

    const auto held = [this](int key) {
        return glfwGetKey(window_, key) == GLFW_PRESS;
    };
    InputActions actions;
    actions.strafe = static_cast<float>(held(GLFW_KEY_D) - held(GLFW_KEY_A));
    actions.forward = static_cast<float>(held(GLFW_KEY_W) - held(GLFW_KEY_S));
    actions.sprint = held(GLFW_KEY_LEFT_SHIFT) || held(GLFW_KEY_RIGHT_SHIFT);
    actions.crouch = held(GLFW_KEY_LEFT_CONTROL) || held(GLFW_KEY_RIGHT_CONTROL);
    const auto pressed = [&held](int key, bool& wasHeld) {
        const bool isHeld = held(key);
        const bool justPressed = isHeld && !wasHeld;
        wasHeld = isHeld;
        return justPressed;
    };
    actions.pause = pressed(GLFW_KEY_ESCAPE, pauseHeld_);
    actions.quit = pressed(GLFW_KEY_X, quitHeld_);
    const bool up = held(GLFW_KEY_UP) || held(GLFW_KEY_W);
    const bool down = held(GLFW_KEY_DOWN) || held(GLFW_KEY_S);
    actions.menuStep = int(down && !downHeld_) - int(up && !upHeld_);
    actions.adjust = int(pressed(GLFW_KEY_RIGHT, rightHeld_)) - int(pressed(GLFW_KEY_LEFT, leftHeld_));
    upHeld_ = up;
    downHeld_ = down;
    actions.confirm = pressed(GLFW_KEY_ENTER, confirmHeld_);
    actions.interact = pressed(GLFW_KEY_E, interactHeld_);
    actions.throwDecoy = pressed(GLFW_KEY_Q, throwDecoyHeld_);
    actions.resetScene = pressed(GLFW_KEY_R, resetSceneHeld_);
#ifdef UMBRA_TEST_BUILD
    actions.moveCrate = pressed(GLFW_KEY_B, moveCrateHeld_);
    actions.switchLevel = pressed(GLFW_KEY_F4, switchLevelHeld_);
    actions.holdPatrol = pressed(GLFW_KEY_F5, holdPatrolHeld_);
    actions.toggleLight = pressed(GLFW_KEY_L, toggleLightHeld_);
#endif
    actions.toggleFixedCamera = pressed(GLFW_KEY_C, toggleFixedCameraHeld_);
    actions.togglePerspective = pressed(GLFW_KEY_V, togglePerspectiveHeld_);
    actions.toggleShadowDepth = pressed(GLFW_KEY_F2, toggleShadowDepthHeld_);
    actions.toggleExposure = pressed(GLFW_KEY_F3, toggleExposureHeld_);
    actions.toggleShadowCaching = pressed(GLFW_KEY_F6, toggleShadowCachingHeld_);
    actions.toggleVolumetricLighting = pressed(GLFW_KEY_F7, toggleVolumetricLightingHeld_);
    actions.toggleAmbientOcclusion = pressed(GLFW_KEY_F8, toggleAmbientOcclusionHeld_);
    actions.toggleBloom = pressed(GLFW_KEY_F9, toggleBloomHeld_);
    actions.toggleOutline = pressed(GLFW_KEY_O, toggleOutlineHeld_);
    actions.toggleToneMapping = pressed(GLFW_KEY_F10, toggleToneMappingHeld_);
    actions.toggleWallLamp = pressed(GLFW_KEY_K, toggleWallLampHeld_);
    actions.toggleMasks = pressed(GLFW_KEY_M, masksHeld_);
    actions.toggleReflections = pressed(GLFW_KEY_I, reflectionsHeld_);
    actions.toggleNormalMaps = pressed(GLFW_KEY_F11, toggleNormalMapsHeld_);
    actions.toggleRoughnessOverride = pressed(GLFW_KEY_F12, toggleRoughnessOverrideHeld_);
    actions.toggleDebug = pressed(GLFW_KEY_F1, toggleDebugHeld_);
    actions.guardView = pressed(GLFW_KEY_TAB, guardViewHeld_);

    double x, y;
    glfwGetCursorPos(window_, &x, &y);
    if (hasCursorSample_) {
        actions.lookX = static_cast<float>(x - cursorX_);
        actions.lookY = static_cast<float>(y - cursorY_);
    }
    if (!cursorCaptured_) {
        int w,h;
        glfwGetWindowSize(window_, &w, &h);
        if (w > 0 && h > 0) {
            actions.aspect = float(w)/h;
            actions.pointerX = float(x/w);
            actions.pointerY = float(y/h);
            actions.pointerMoved = actions.lookX != 0 || actions.lookY != 0;
            actions.mouseDown = glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
            actions.click = actions.mouseDown && !clickHeld_;
            clickHeld_ = actions.mouseDown;
        }
    }
    cursorX_ = x;
    cursorY_ = y;
    hasCursorSample_ = true;
    return actions;
}
}

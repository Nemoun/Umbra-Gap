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
    bool pause = false;
    bool quit = false;
    bool confirm = false;
    int menuStep = 0, adjust = 0;
    float pointerX = 0, pointerY = 0, aspect = 16.f/9;
    bool pointerMoved = false, mouseDown = false, click = false;
    bool moveCrate = false;
    bool interact = false;
    bool throwDecoy = false;
    bool resetScene = false;
    bool switchLevel = false;
    bool holdPatrol = false;
    bool toggleWallLamp = false;
    bool toggleLight = false;
    bool toggleFixedCamera = false;
    bool togglePerspective = false;
    bool toggleShadowDepth = false;
    bool toggleExposure = false;
    bool toggleShadowCaching = false;
    bool toggleVolumetricLighting = false;
    bool toggleAmbientOcclusion = false;
    bool toggleBloom = false;
    bool toggleOutline = false;
    bool toggleToneMapping = false;
    bool toggleMasks = false;
    bool toggleReflections = false;
    bool toggleNormalMaps = false;
    bool toggleRoughnessOverride = false;
    bool toggleDebug = false;
    bool guardView = false;
};

class Input {
public:
    explicit Input(GLFWwindow* window);
    InputActions sample();
    void captureCursor(bool captured);

private:
    GLFWwindow* window_;
    double cursorX_ = 0.0;
    double cursorY_ = 0.0;
    bool hasCursorSample_ = false;
    bool cursorCaptured_ = false;
    bool pauseHeld_ = false;
    bool quitHeld_ = false;
    bool confirmHeld_ = false;
    bool leftHeld_ = false, rightHeld_ = false;
    bool upHeld_ = false, downHeld_ = false, clickHeld_ = false;
    bool moveCrateHeld_ = false;
    bool interactHeld_ = false;
    bool throwDecoyHeld_ = false;
    bool resetSceneHeld_ = false;
    bool switchLevelHeld_ = false;
    bool holdPatrolHeld_ = false;
    bool toggleWallLampHeld_ = false;
    bool toggleLightHeld_ = false;
    bool toggleFixedCameraHeld_ = false;
    bool togglePerspectiveHeld_ = false;
    bool toggleShadowDepthHeld_ = false;
    bool toggleExposureHeld_ = false;
    bool toggleShadowCachingHeld_ = false;
    bool toggleVolumetricLightingHeld_ = false;
    bool toggleAmbientOcclusionHeld_ = false;
    bool toggleBloomHeld_ = false;
    bool toggleOutlineHeld_ = false;
    bool toggleToneMappingHeld_ = false;
    bool masksHeld_ = false;
    bool reflectionsHeld_ = false;
    bool toggleNormalMapsHeld_ = false;
    bool toggleRoughnessOverrideHeld_ = false;
    bool toggleDebugHeld_ = false;
    bool guardViewHeld_ = false;
};
}

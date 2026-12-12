#pragma once

#include "SceneSnapshot.hpp"

namespace umbra {
enum class Gesture { None, Throw, Press, Collect, Shock };

struct MotionInput {
    Vec3 feet;
    Vec3 delta;
    float yaw;
    bool crouch = false;
    bool sneak = false;
    const Transform* box = nullptr;
    bool guard = false;
    bool searching = false;
    float alert = 0;
    bool lamp = false;
};

struct CharacterPose {
    bool styled = false;
    float body = 0, head = 0, time = 0, run = 0, sneak = 0, bob = 0;
    float sway = 0, strap = 0, recoil = 0, reach = 0, grip = 0;
    float scan = 0, raise = 0, alert = 0;
    bool lamp = false, searching = false;
    Gesture gesture = Gesture::None;
    float progress = 0;
    Vec3 pickup;
    Vec3 feetOffset[2]{}, hands[2]{};

    float gait = 0.0f;
    float stride = 0.0f;
    float crouch = 0.0f;
};

class CharacterMotion {
public:
    void step(float distance, bool crouched, float seconds);
    void trigger(Gesture gesture, Vec3 direction, Vec3 pickup = {});
    std::optional<Vec3> animate(const MotionInput& input, float seconds);
    CharacterPose pose() const { return pose_; }

private:
    bool initialized_ = false;
    float eventTime_ = 0, eventYaw_ = 0, lastSpeed_ = 0;
    float swaySpeed_ = 0, strapSpeed_ = 0, recoilSpeed_ = 0;
    float cycle_ = 0.0f;
    CharacterPose pose_;
};

struct CharacterPart {
    Transform transform;
    float pitch;
    MaterialKind material;
    MeshKind mesh;
    Vec3 tint{1,1,1};
    Vec3 glow{};
};

std::vector<CharacterPart> styledParts(Vec3 feet, float yaw, float height, CharacterPose pose, bool guard);
std::array<CharacterPart, 21> characterParts(Vec3 feet, float yaw, float height,
                                              CharacterPose pose, bool guard, Vec3* rightHand = nullptr);
}

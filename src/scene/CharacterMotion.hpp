#pragma once

#include "SceneSnapshot.hpp"

namespace umbra {
struct CharacterPose {
    float gait = 0.0f;
    float stride = 0.0f;
    float crouch = 0.0f;
};

class CharacterMotion {
public:
    void step(float distance, bool crouched, float seconds);
    CharacterPose pose() const { return pose_; }

private:
    float cycle_ = 0.0f;
    CharacterPose pose_;
};

struct CharacterPart {
    Transform transform;
    float pitch;
    MaterialKind material;
    MeshKind mesh;
};

std::array<CharacterPart, 21> characterParts(Vec3 feet, float yaw, float height,
                                              CharacterPose pose, bool guard, Vec3* rightHand = nullptr);
}

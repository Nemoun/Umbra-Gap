#pragma once

#include "../scene/SceneSnapshot.hpp"

#include <array>
#include <optional>

namespace umbra {
class CollisionWorld;

struct SoundEvent {
    Vec3 position;
    float radius;
    bool decoy;
};

using StepSounds = std::array<std::optional<SoundEvent>, 2>;

struct DecoyImpact {
    SoundEvent sound;
    Vec3 contact;
    ObjectId object;
};

struct DecoyPose {
    Vec3 center;
    float yaw;
    float pitch;
};

class NoiseActions {
public:
    std::optional<SoundEvent> footsteps(Vec3 before, Vec3 after, bool sprint, bool crouch);
    bool flying() const { return flightTime_ > 0; }
    void throwDecoy(Vec3 feet, Vec3 heading, std::optional<Vec3> aim = std::nullopt);
    std::optional<DecoyImpact> stepDecoy(float seconds, const CollisionWorld& collision);
    std::optional<DecoyPose> decoyPose() const;
    std::optional<Vec3> decoyPosition() const;

private:
    float strideDistance_ = 0.0f;
    Vec3 decoy_;
    Vec3 velocity_;
    float flightTime_ = 0.0f;
    float markerTime_ = 0.0f;
};
}

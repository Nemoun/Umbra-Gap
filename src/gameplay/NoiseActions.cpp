#include "NoiseActions.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
std::optional<SoundEvent> NoiseActions::footsteps(Vec3 before, Vec3 after, bool sprint, bool crouch) {
    const float distance = std::hypot(after.x - before.x, after.z - before.z);
    if (distance <= 0.0001f) {
        return std::nullopt;
    }
    const float stride = crouch ? 0.55f : sprint ? 0.95f : 0.72f;
    strideDistance_ += distance;
    if (strideDistance_ < stride) {
        return std::nullopt;
    }
    strideDistance_ = std::fmod(strideDistance_, stride);
    return SoundEvent{after, crouch ? 1.4f : sprint ? 7.0f : 4.0f, false};
}

void NoiseActions::throwDecoy(Vec3 feet, Vec3 heading) {
    if (flightTime_ > 0.0f) {
        return;
    }
    decoy_ = {feet.x, feet.y + 0.75f, feet.z};
    velocity_ = {heading.x * 5.8f, 2.8f, heading.z * 5.8f};
    flightTime_ = 2.0f;
    markerTime_ = 0.0f;
}

std::optional<SoundEvent> NoiseActions::stepDecoy(float seconds, const CollisionWorld& collision) {
    markerTime_ = std::max(0.0f, markerTime_ - seconds);
    if (flightTime_ <= 0.0f) {
        return std::nullopt;
    }

    const Vec3 end{decoy_.x + velocity_.x * seconds,
                   decoy_.y + (velocity_.y - 4.9f * seconds) * seconds,
                   decoy_.z + velocity_.z * seconds};
    const auto hit = collision.castSegment(decoy_, end, CollisionMask::Solid);
    if (!hit) {
        decoy_ = end;
        flightTime_ = std::max(0.0f, flightTime_ - seconds);
        velocity_.y -= 9.8f * seconds;
        return std::nullopt;
    }

    const float t = std::max(0.0f, hit->fraction - 0.01f);
    decoy_ = {decoy_.x + (end.x - decoy_.x) * t, decoy_.y + (end.y - decoy_.y) * t,
              decoy_.z + (end.z - decoy_.z) * t};
    const Vec3 below{decoy_.x, decoy_.y - 8.0f, decoy_.z};
    if (const auto floor = collision.castSegment(decoy_, below, CollisionMask::Solid)) {
        decoy_.y -= 8.0f * floor->fraction;
    }
    flightTime_ = 0.0f;
    markerTime_ = 5.0f;
    return SoundEvent{decoy_, 8.0f, true};
}

std::optional<DecoyPose> NoiseActions::decoyPose() const {
    if (!decoyPosition()) return std::nullopt;
    const float yaw = std::atan2(velocity_.x, velocity_.z);
    const bool flying = flightTime_ > 0.0f;
    const float pitch = flying ? 0.3f + (2.0f - flightTime_) * 9.0f : 1.5707963f;
    return DecoyPose{{decoy_.x, decoy_.y + (flying ? 0.0f : 0.132f), decoy_.z}, yaw, pitch};
}

std::optional<Vec3> NoiseActions::decoyPosition() const {
    return flightTime_ > 0.0f || markerTime_ > 0.0f ? std::optional<Vec3>{decoy_} : std::nullopt;
}
}

#include "GuardAI.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace umbra {
namespace {
float groundDistance(Vec3 a, Vec3 b) {
    return std::hypot(a.x - b.x, a.z - b.z);
}
}

GuardAI::GuardAI(const GuardRoute& route) : route_(route), position_(route.waypoints.front()) {
    for (const Vec3 point : route_.waypoints) {
        if (point.x != position_.x || point.z != position_.z) {
            yaw_ = std::atan2(point.x - position_.x, point.z - position_.z);
            break;
        }
    }
    next_ = 1 % route_.waypoints.size();
    if (route_.initialYaw) yaw_ = *route_.initialYaw;
}

void GuardAI::advancePatrol(float seconds) {
    float length = 0;
    for (std::size_t i = 0; i < route_.waypoints.size(); ++i) {
        length += groundDistance(route_.waypoints[i], route_.waypoints[(i + 1) % route_.waypoints.size()]);
    }
    if (length > 0) patrol(std::fmod(1.1f * seconds, length));
}

std::optional<SceneLight> GuardAI::flashlight(CharacterPose pose) const {
    if (!route_.flashlight) {
        return std::nullopt;
    }
    SceneLight light = *route_.flashlight;
    const float aim = yaw_ + pose.scan;
    const Vec3 facing{std::sin(aim), 0.0f, std::cos(aim)};
    const float pitch = std::atan2(light.direction.y,light.direction.z) + .14f*pose.raise;
    if (pose.styled) {
        light.direction.y = std::sin(pitch);
        light.direction.z = std::cos(pitch);
    }
    light.direction = {facing.x * light.direction.z, light.direction.y, facing.z * light.direction.z};
    Vec3 hand;
    characterParts(position_, yaw_, 1.72f, pose, true, &hand);
    constexpr float gripToLens = 0.20f;
    light.position = {hand.x + gripToLens * light.direction.x, hand.y + gripToLens * light.direction.y,
                      hand.z + gripToLens * light.direction.z};
    return light;
}

void GuardAI::patrol(float distance) {
    for (std::size_t i = 0; i < route_.waypoints.size() && distance > 0.0f; ++i) {
        const Vec3 target = route_.waypoints[next_];
        const Vec3 delta{target.x - position_.x, target.y - position_.y, target.z - position_.z};
        const float length = std::hypot(delta.x, delta.y, delta.z);
        if (delta.x != 0.0f || delta.z != 0.0f) {
            yaw_ = std::atan2(delta.x, delta.z);
        }
        if (distance < length) {
            const float t = distance / length;
            position_ = {position_.x + delta.x * t, position_.y + delta.y * t, position_.z + delta.z * t};
            return;
        }
        position_ = target;
        next_ = (next_ + 1) % route_.waypoints.size();
        distance -= length;
    }
}

bool GuardAI::walkTo(Vec3 goal, float distance, float arrival, const CollisionWorld& collision) {
    const float remaining = groundDistance(goal, position_);
    if (remaining <= arrival) {
        return true;
    }
    const float x = goal.x - position_.x;
    const float z = goal.z - position_.z;
    yaw_ = std::atan2(x, z);
    const float scale = std::min(distance, remaining) / remaining;
    position_ = collision.moveCapsule({position_, 0.28f, 1.7f}, {x * scale, 0.0f, z * scale});
    return groundDistance(goal, position_) <= arrival;
}

void GuardAI::startReturn(const CollisionWorld& collision) {
    float closest = std::numeric_limits<float>::infinity();
    soundTarget_ = patrolOrigin_;
    for (std::size_t i = 0; i < route_.waypoints.size(); ++i) {
        const Vec3 point = route_.waypoints[i];
        const float distance = groundDistance(point, position_);
        if (distance >= closest) {
            continue;
        }
        const Vec3 end = collision.moveCapsule({position_, 0.28f, 1.7f},
                                               {point.x - position_.x, 0.0f, point.z - position_.z});
        if (groundDistance(end, point) < 0.06f) {
            closest = distance;
            soundTarget_ = point;
            next_ = (i + 1) % route_.waypoints.size();
        }
    }
    activity_ = GuardActivity::Return;
}

void GuardAI::moveForActivity(float seconds, const CollisionWorld& collision) {
    if (activity_ == GuardActivity::Patrol) {
        patrol(1.1f * seconds);
        return;
    }
    if (seesPlayer_) {
        return;
    }
    switch (activity_) {
    case GuardActivity::Investigate:
        activityTime_ += seconds;
        if (walkTo(soundTarget_, 1.65f * seconds, 0.32f, collision) || activityTime_ >= 7.0f) {
            activity_ = GuardActivity::Search;
            activityTime_ = 0.0f;
        }
        break;
    case GuardActivity::Search:
        activityTime_ += seconds;
        yaw_ = std::remainder(yaw_ + 2.0943951f * seconds, 6.2831853f);
        if (activityTime_ >= 3.0f && alert_ < 0.25f) {
            startReturn(collision);
        }
        break;
    case GuardActivity::Return:
        if (walkTo(soundTarget_, 1.4f * seconds, 0.03f, collision)) {
            activity_ = GuardActivity::Patrol;
            investigatingDecoy_ = false;
            if (route_.waypoints.size() == 1 && route_.initialYaw) yaw_ = *route_.initialYaw;
        }
        break;
    case GuardActivity::Patrol:
        break;
    }
}

void GuardAI::hear(const StepSounds& sounds, const CollisionWorld& collision) {
    if (route_.hearingDistance == 0.0f) return;
    for (const auto& sound : sounds) {
        if (!sound || groundDistance(sound->position, position_) > std::min(sound->radius, route_.hearingDistance) ||
            (investigatingDecoy_ && activity_ != GuardActivity::Return && !sound->decoy)) {
            continue;
        }
        if (route_.hearingOccluded && collision.castSegment(eye(),
                {sound->position.x, sound->position.y + .65f, sound->position.z}, CollisionMask::Sight)) continue;
        if (activity_ == GuardActivity::Patrol) {
            patrolOrigin_ = position_;
        }
        soundTarget_ = sound->position;
        investigatingDecoy_ = sound->decoy;
        activity_ = GuardActivity::Investigate;
        activityTime_ = 0.0f;
        return;
    }
}

std::optional<Vec3> GuardAI::stepStyled(CharacterMotion& motion, float seconds, const Transform& player,
                                        float exposure, const CollisionWorld& collision, bool hold, const StepSounds& sounds) {
    const Vec3 before = position_;
    const float previous = alert_;
    step(seconds, player, exposure, collision, hold, sounds);
    if (previous < .12f && alert_ >= .12f && activity_ == GuardActivity::Patrol) hesitation_ = .32f;
    const bool looking = activity_ == GuardActivity::Search || hesitation_ > 0;
    MotionInput input{position_, {position_.x-before.x,0,position_.z-before.z}, yaw_, false, false,
                      nullptr, true, looking, alert_, route_.flashlight.has_value()};
    return motion.animate(input,seconds);
}

void GuardAI::step(float seconds, const Transform& player, float exposure,
                   const CollisionWorld& collision, bool holdPatrol, const StepSounds& sounds) {
    if (!holdPatrol) {
        if (hesitation_ > 0 && activity_ == GuardActivity::Patrol) hesitation_ -= seconds;
        else {
            hesitation_ = 0;
            moveForActivity(seconds, collision);
        }
    }
    const float light = std::clamp(exposure, 0.0f, 1.0f);
    const float range = visionRange(light);
    const Vec3 eye = this->eye();
    const float forwardX = std::sin(yaw_);
    const float forwardZ = std::cos(yaw_);
    const float coneCos = std::cos(visionHalfAngle);
    seesPlayer_ = false;
    for (const float height : {0.70f, 0.0f, -0.76f}) {
        const Vec3 point{player.center.x, player.center.y + height * player.halfSize.y, player.center.z};
        const Vec3 delta{point.x - eye.x, point.y - eye.y, point.z - eye.z};
        const float distance = std::hypot(delta.x, delta.y, delta.z);
        if (distance <= range && forwardX * delta.x + forwardZ * delta.z >= coneCos * distance &&
            !collision.castSegment(eye, point, CollisionMask::Sight)) {
            seesPlayer_ = true;
            break;
        }
    }
    const float rate = seesPlayer_ ? 0.25f + 0.55f * light : -0.35f;
    alert_ = std::clamp(alert_ + rate * seconds, 0.0f, 1.0f);
    detected_ = detected_ || alert_ >= 1.0f;
    if (!holdPatrol && !seesPlayer_ && !detected_) {
        hear(sounds, collision);
    }
}

float GuardAI::visionRange(float exposure) {
    return 2.0f + 10.0f * std::clamp(exposure, 0.0f, 1.0f);
}
}

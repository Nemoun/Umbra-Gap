#include "GuardAI.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
GuardAI::GuardAI(const GuardRoute& route) : route_(route), position_(route.waypoints.front()) {
    for (const Vec3 point : route_.waypoints) {
        if (point.x != position_.x || point.z != position_.z) {
            yaw_ = std::atan2(point.x - position_.x, point.z - position_.z);
            break;
        }
    }
    next_ = 1 % route_.waypoints.size();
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

void GuardAI::step(float seconds, const Transform& player, float exposure,
                   const CollisionWorld& collision, bool holdPatrol) {
    if (!holdPatrol) {
        patrol(1.1f * seconds);
    }
    const float light = std::clamp(exposure, 0.0f, 1.0f);
    const float range = 2.0f + 10.0f * light;
    const Vec3 eye{position_.x, position_.y + 1.55f, position_.z};
    const float forwardX = std::sin(yaw_);
    const float forwardZ = std::cos(yaw_);
    constexpr float coneCos = 0.6427876f; // 50 degrees half-angle.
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
}
}

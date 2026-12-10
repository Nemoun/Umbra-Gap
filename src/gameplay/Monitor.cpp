#include "Monitor.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
Monitor::Monitor(MonitorDefinition definition) : definition_(definition) {}

SceneLight Monitor::projection() const {
    SceneLight light;
    light.position = definition_.position;
    light.direction = definition_.direction;
    light.innerAngle = definition_.halfAngle * 0.94f;
    light.outerAngle = definition_.halfAngle;
    light.range = definition_.range;
    light.intensity = 3.6f;
    light.enabled = active();
    light.color = {1.0f, 0.052f, 0.028f};
    light.id = definition_.id;
    return light;
}

bool Monitor::contains(Vec3 point) const {
    const auto& p = definition_.position;
    const auto& d = definition_.direction;
    const Vec3 offset{point.x - p.x, point.y - p.y, point.z - p.z};
    const float distance = std::hypot(offset.x, offset.y, offset.z);
    const float forward = offset.x * d.x + offset.y * d.y + offset.z * d.z;
    // Leave the dim fringe as an approach margin around the visibly lit area.
    constexpr float alertRangeScale = 0.89f;
    constexpr float alertAngleScale = 0.90f;
    return distance <= definition_.range * alertRangeScale &&
           forward >= distance * std::cos(definition_.halfAngle * alertAngleScale);
}

std::array<Vec3, 3> Monitor::samplePoints(const Transform& player) const {
    auto head = player.center;
    auto feet = player.center;
    head.y += 0.70f * player.halfSize.y;
    feet.y -= 0.76f * player.halfSize.y;
    return {head, player.center, feet};
}

void Monitor::suspend(float seconds) {
    if (active()) {
        remaining_ = seconds;
    }
}

void Monitor::step(float seconds, const Transform& player, const CollisionWorld& collision, bool selected) {
    remaining_ = std::max(0.0f, remaining_ - seconds);
    points_.fill(ScanPoint::Outside);
    bool visible = false;
    if (selected && active()) {
        const auto positions = samplePoints(player);
        for (std::size_t i = 0; i < positions.size(); ++i) {
            if (contains(positions[i])) {
                const bool blocked = collision.castSegment(definition_.position, positions[i], CollisionMask::Sight).has_value();
                points_[i] = blocked ? ScanPoint::Blocked : ScanPoint::Visible;
                visible = visible || !blocked;
            }
        }
    }
    alert_ = std::clamp(alert_ + (visible ? 1.70f : -0.65f) * seconds, 0.0f, 1.0f);
}
}

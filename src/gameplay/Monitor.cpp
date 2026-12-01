#include "Monitor.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace umbra {
Monitor::Monitor(MonitorDefinition definition) : definition_(definition) {
    // Project a slice through standing torso height onto the ground.
    constexpr int sectors = 48;
    constexpr int steps = 48;
    constexpr float markerY = 0.045f;
    std::array<std::optional<std::array<Vec3, 2>>, sectors> slices{};
    for (int i = 0; i < sectors; ++i) {
        const float angle = 6.2831853f * i / sectors;
        const float dx = std::sin(angle);
        const float dz = std::cos(angle);
        for (int j = 0; j <= steps; ++j) {
            const float distance = definition_.range * j / steps;
            Vec3 point{definition_.position.x + dx * distance, 0.70f,
                       definition_.position.z + dz * distance};
            if (contains(point)) {
                point.y = markerY;
                if (!slices[i]) {
                    slices[i] = std::array<Vec3, 2>{point, point};
                }
                (*slices[i])[1] = point;
            }
        }
    }
    const auto edge = [&](Vec3 a, Vec3 b) {
        const float dx = b.x - a.x;
        const float dz = b.z - a.z;
        const float length = std::hypot(dx, dz);
        if (length > 0.01f) {
            footprint_.push_back({{(a.x + b.x) * 0.5f, markerY, (a.z + b.z) * 0.5f},
                                  {0.026f, 0.015f, length * 0.5f}, std::atan2(dx, dz)});
        }
    };
    for (int i = 0; i < sectors; ++i) {
        const auto& current = slices[i];
        const auto& next = slices[(i + 1) % sectors];
        if (current && next) {
            edge((*current)[0], (*next)[0]);
            edge((*current)[1], (*next)[1]);
        } else if (current || next) {
            const auto& cap = current ? *current : *next;
            edge(cap[0], cap[1]);
        }
    }
}

bool Monitor::contains(Vec3 point) const {
    const auto& p = definition_.position;
    const auto& d = definition_.direction;
    const Vec3 offset{point.x - p.x, point.y - p.y, point.z - p.z};
    const float distance = std::hypot(offset.x, offset.y, offset.z);
    const float forward = offset.x * d.x + offset.y * d.y + offset.z * d.z;
    return distance <= definition_.range && forward >= distance * std::cos(definition_.halfAngle);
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

void Monitor::step(float seconds, const Transform& player, const CollisionWorld& collision) {
    remaining_ = std::max(0.0f, remaining_ - seconds);
    points_.fill(ScanPoint::Outside);
    bool visible = false;
    if (active()) {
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

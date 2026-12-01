#pragma once

#include "../scene/LevelLoader.hpp"

#include <array>

namespace umbra {
class CollisionWorld;

enum class ScanPoint { Outside, Blocked, Visible };

class Monitor {
public:
    explicit Monitor(MonitorDefinition definition);
    const MonitorDefinition& definition() const { return definition_; }
    bool active() const { return definition_.enabled && remaining_ == 0.0f; }
    float remaining() const { return remaining_; }
    float alert() const { return alert_; }
    const std::array<ScanPoint, 3>& points() const { return points_; }
    const std::vector<Transform>& footprint() const { return footprint_; }
    bool contains(Vec3 point) const;
    std::array<Vec3, 3> samplePoints(const Transform& player) const;
    void suspend(float seconds);
    void step(float seconds, const Transform& player, const CollisionWorld& collision);

private:
    MonitorDefinition definition_;
    float remaining_ = 0.0f;
    float alert_ = 0.0f;
    std::array<ScanPoint, 3> points_{};
    std::vector<Transform> footprint_;
};
}

#pragma once

#include "../scene/SceneSnapshot.hpp"

#include <optional>

namespace umbra {
struct Capsule {
    Vec3 feet;
    float radius;
    float height;
};

struct SegmentHit {
    ObjectId object;
    float fraction;
};

class CollisionWorld {
public:
    explicit CollisionWorld(const SceneBoxes& boxes) : boxes_(boxes) {}
    bool overlaps(const Capsule& capsule) const;
    // Slide a non-overlapping capsule at its current height.
    Vec3 moveCapsule(Capsule capsule, Vec3 displacement) const;
    std::optional<SegmentHit> castSegment(Vec3 start, Vec3 end, CollisionMask mask,
                                         float padding = 0.0f,
                                         std::optional<ObjectId> ignored = std::nullopt) const;

private:
    const SceneBoxes& boxes_;
};
}

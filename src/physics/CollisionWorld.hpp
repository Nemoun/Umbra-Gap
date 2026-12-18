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
    float limitCapsuleTrack(const Capsule& capsule, float dx) const;
    float limitBoxTrack(ObjectId id, float dx, std::optional<ObjectId> linked = std::nullopt) const;
    std::optional<SegmentHit> castSegment(Vec3 start, Vec3 end, CollisionMask mask,
                                         float padding = 0.0f,
                                         std::optional<ObjectId> ignored = std::nullopt,
                                         bool cameraCutaway = false) const;

private:
    const SceneBoxes& boxes_;
};
}

#include "CollisionWorld.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace umbra {
namespace {
constexpr float skin = 0.001f;

Vec3 subtract(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 rotateY(Vec3 vector, float yaw) {
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    return {c * vector.x + s * vector.z, vector.y, -s * vector.x + c * vector.z};
}

float horizontalRadius(const Capsule& capsule, const Transform& box) {
    const float axisBottom = capsule.feet.y + capsule.radius;
    const float axisTop = capsule.feet.y + capsule.height - capsule.radius;
    const float gap = std::max({0.0f, box.center.y - box.halfSize.y - axisTop,
                              axisBottom - (box.center.y + box.halfSize.y)});
    if (gap >= capsule.radius) {
        return 0.0f;
    }
    return std::sqrt(capsule.radius * capsule.radius - gap * gap);
}

struct SweepHit {
    float fraction = 2.0f;
    Vec3 normal;
};

bool insideFootprint(Vec3 position, Vec3 size, float radius) {
    const float x = std::abs(position.x) - size.x;
    const float z = std::abs(position.z) - size.z;
    const float dx = std::max(x, 0.0f);
    const float dz = std::max(z, 0.0f);
    return dx * dx + dz * dz < radius * radius;
}

SweepHit sweepFootprint(Vec3 position, Vec3 delta, Vec3 size, float radius) {
    SweepHit hit;
    const auto consider = [&](float time, Vec3 normal) {
        if (time >= 0.0f && time <= 1.0f && time < hit.fraction &&
            delta.x * normal.x + delta.z * normal.z < 0.0f) {
            hit = {time, normal};
        }
    };

    // A circle swept against a rectangle contacts a flat side or a rounded corner.
    for (const float sign : {-1.0f, 1.0f}) {
        if (delta.x * sign < 0.0f) {
            const float time = (sign * (size.x + radius) - position.x) / delta.x;
            if (std::abs(position.z + time * delta.z) <= size.z) {
                consider(time, {sign, 0.0f, 0.0f});
            }
        }
        if (delta.z * sign < 0.0f) {
            const float time = (sign * (size.z + radius) - position.z) / delta.z;
            if (std::abs(position.x + time * delta.x) <= size.x) {
                consider(time, {0.0f, 0.0f, sign});
            }
        }
    }
    const float speedSquared = delta.x * delta.x + delta.z * delta.z;
    for (const float xSign : {-1.0f, 1.0f}) {
        for (const float zSign : {-1.0f, 1.0f}) {
            const float x = position.x - xSign * size.x;
            const float z = position.z - zSign * size.z;
            const float dot = x * delta.x + z * delta.z;
            const float distanceSquared = x * x + z * z - radius * radius;
            const float discriminant = dot * dot - speedSquared * distanceSquared;
            if (dot >= 0.0f || discriminant <= 0.0f) {
                continue;
            }
            const float time = distanceSquared / (-dot + std::sqrt(discriminant));
            const float normalX = x + time * delta.x;
            const float normalZ = z + time * delta.z;
            if (normalX * xSign >= 0.0f && normalZ * zSign >= 0.0f) {
                consider(time, {normalX / radius, 0.0f, normalZ / radius});
            }
        }
    }
    return hit;
}

std::optional<float> segmentBox(Vec3 start, Vec3 delta, Vec3 size, float padding) {
    const std::array<float, 3> point{start.x, start.y, start.z};
    const std::array<float, 3> direction{delta.x, delta.y, delta.z};
    const std::array<float, 3> halfSize{size.x + padding, size.y + padding, size.z + padding};
    float enter = 0.0f;
    float exit = 1.0f;
    for (std::size_t i = 0; i < point.size(); ++i) {
        if (direction[i] == 0.0f) {
            if (std::abs(point[i]) > halfSize[i]) {
                return std::nullopt;
            }
            continue;
        }
        const float lower = (-halfSize[i] - point[i]) / direction[i];
        const float upper = (halfSize[i] - point[i]) / direction[i];
        enter = std::max(enter, std::min(lower, upper));
        exit = std::min(exit, std::max(lower, upper));
        if (enter > exit) {
            return std::nullopt;
        }
    }
    return enter;
}
}

bool CollisionWorld::overlaps(const Capsule& capsule) const {
    for (const SceneBox& box : boxes_) {
        if (!matchesMask(box.collision, CollisionMask::Solid)) {
            continue;
        }
        const Transform& pose = box.transform;
        const float radius = horizontalRadius(capsule, pose);
        const Vec3 position = rotateY(subtract(capsule.feet, pose.center), -pose.yaw);
        if (radius > 0.0f && insideFootprint(position, pose.halfSize, radius)) {
            return true;
        }
    }
    return false;
}

Vec3 CollisionWorld::moveCapsule(Capsule capsule, Vec3 displacement) const {
    // Each sweep covers the entire remaining movement, including across thin geometry.
    for (int contact = 0; contact < 4; ++contact) {
        const float length = std::hypot(displacement.x, displacement.z);
        if (length == 0.0f) {
            break;
        }
        SweepHit nearest;
        for (const SceneBox& box : boxes_) {
            if (!matchesMask(box.collision, CollisionMask::Solid)) {
                continue;
            }
            const Transform& pose = box.transform;
            const float radius = horizontalRadius(capsule, pose);
            if (radius == 0.0f) {
                continue;
            }
            const Vec3 position = rotateY(subtract(capsule.feet, pose.center), -pose.yaw);
            const auto hit = sweepFootprint(position, rotateY(displacement, -pose.yaw),
                                            pose.halfSize, radius);
            if (hit.fraction < nearest.fraction) {
                nearest = {hit.fraction, rotateY(hit.normal, pose.yaw)};
            }
        }

        const float travel = nearest.fraction > 1.0f ? 1.0f :
            std::max(0.0f, nearest.fraction - skin / length);
        capsule.feet.x += displacement.x * travel;
        capsule.feet.z += displacement.z * travel;
        const float into = std::min(0.0f, displacement.x * nearest.normal.x +
                                         displacement.z * nearest.normal.z);
        displacement.x = (displacement.x - into * nearest.normal.x) * (1.0f - travel);
        displacement.z = (displacement.z - into * nearest.normal.z) * (1.0f - travel);
    }
    return capsule.feet;
}

std::optional<SegmentHit> CollisionWorld::castSegment(Vec3 start, Vec3 end, CollisionMask mask,
                                                       float padding, std::optional<ObjectId> ignored) const {
    const Vec3 delta = subtract(end, start);
    std::optional<SegmentHit> nearest;
    for (const SceneBox& box : boxes_) {
        if (!matchesMask(box.collision, mask) || box.id == ignored) {
            continue;
        }
        const Transform& pose = box.transform;
        const auto hit = segmentBox(rotateY(subtract(start, pose.center), -pose.yaw),
                                    rotateY(delta, -pose.yaw), pose.halfSize, padding);
        if (hit && (!nearest || *hit < nearest->fraction)) {
            nearest = SegmentHit{box.id, *hit};
        }
    }
    return nearest;
}
}

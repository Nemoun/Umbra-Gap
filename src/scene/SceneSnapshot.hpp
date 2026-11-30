#pragma once

#include "../math/Vec3.hpp"

#include <array>
#include <cstdint>

namespace umbra {
enum class ObjectId : std::uint32_t {
    Ground = 1,
    Crate = 2,
    LampStand = 3,
    LampHead = 4,
    ThinWall = 5,
    DisplayBase = 6,
    DisplayGlass = 7,
    CrateStop = 8,
    ExitLaneLeft = 9,
    ExitLaneRight = 10
};

struct Transform {
    Vec3 center;
    Vec3 halfSize;
    float yaw = 0.0f;
};

enum class CollisionMask : std::uint8_t {
    None = 0,
    Solid = 1,
    Camera = 2,
    Sight = 4,
    Light = 8,
    Opaque = 15
};

constexpr CollisionMask operator|(CollisionMask left, CollisionMask right) {
    return static_cast<CollisionMask>(static_cast<unsigned>(left) | static_cast<unsigned>(right));
}

constexpr bool matchesMask(CollisionMask mask, CollisionMask query) {
    return (static_cast<unsigned>(mask) & static_cast<unsigned>(query)) != 0;
}

struct SceneBox {
    ObjectId id;
    Transform transform;
    float brightness;
    CollisionMask collision = CollisionMask::Opaque;
    float opacity = 1.0f;
};

using SceneBoxes = std::array<SceneBox, 10>;

struct SceneLight {
    ObjectId source;
    Vec3 position;
    Vec3 direction;
    float innerAngle;
    float outerAngle;
    float range;
    float intensity;
    bool enabled;
};

struct SceneSnapshot {
    std::uint64_t frame;
    std::uint64_t generation;
    SceneBoxes boxes;
    SceneLight light;
};
}

#pragma once

#include "../math/Vec3.hpp"

#include <array>
#include <cstdint>

namespace umbra {
enum class ObjectId : std::uint32_t {
    Ground = 1,
    Crate = 2,
    LampStand = 3,
    LampHead = 4
};

struct Transform {
    Vec3 center;
    Vec3 halfSize;
    float yaw = 0.0f;
};

struct SceneBox {
    ObjectId id;
    Transform transform;
    float brightness;
};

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
    std::array<SceneBox, 4> boxes;
    SceneLight light;
};
}

#pragma once

#include "Appearance.hpp"
#include "../math/Vec3.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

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

struct Decoration {
    std::string mesh;
    float maxDistance;
    int palette;
    int swatch;
    int batch;
    int emissiveSwatch = -1;
    bool fountainWater = false;
};

struct SceneBox {
    ObjectId id;
    Transform transform;
    float brightness;
    CollisionMask collision = CollisionMask::Opaque;
    float opacity = 1.0f;
    MeshKind mesh = MeshKind::Box;
    MaterialKind material = MaterialKind::Graybox;
    bool visualOnly = false;
    bool cutawayAbove = false;
    LookSurface lookSurface = LookSurface::Default;
    std::optional<Decoration> decoration;
    bool proxyOnly = false;
};

using SceneBoxes = std::vector<SceneBox>;

struct SceneLight {
    std::optional<ObjectId> source;
    Vec3 position;
    Vec3 direction;
    float innerAngle = 0.0f;
    float outerAngle = 0.0f;
    float range = 1.0f;
    float intensity = 0.0f;
    bool enabled = false;
    Vec3 color{1.0f, 1.0f, 1.0f};
    bool directional = false;
    float visualIntensityScale = 1.0f;
    std::uint32_t id = 0;
    bool volumetric = false;
    std::optional<ObjectId> breakableFixture;
    bool broken = false;
    bool handheld = false;
    bool wallLamp = false;
};

inline constexpr int maxExposureLights = 4;
inline constexpr int maxMonitorLights = 2;
inline constexpr int maxSceneLights = maxExposureLights + maxMonitorLights;
using SceneLights = std::array<SceneLight, maxSceneLights>;

struct WallLamp {
    Vec3 position;
    Vec3 radiance;
    Vec3 wallNormal;
    float range;
    float wallDistance;
};

struct SceneSnapshot {
    std::uint64_t frame;
    std::uint64_t generation;
    SceneBoxes boxes;
    SceneLights lights;
    std::optional<WallLamp> accent{};
    bool lampBroken = false;
    std::optional<RegionLook> look;
    // Legacy fixtures can still address their original spotlight. The v2
    // color, probe and depth passes resolve the same logical ID to a slot.
    int primarySlot() const {
        for (int i = 0; i < maxExposureLights; ++i) {
            if (lights[i].source == ObjectId::LampHead) return i;
        }
        for (int i = 0; i < maxExposureLights; ++i) {
            if (lights[i].volumetric) return i;
        }
        return 0;
    }
};
}

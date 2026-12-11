#pragma once

#include "SceneSnapshot.hpp"

#include <filesystem>
#include <string>

namespace umbra {
struct PlayerSpawn {
    Vec3 position;
    float yaw;
};

struct GuardRoute {
    std::uint32_t id;
    std::vector<Vec3> waypoints;
    std::optional<SceneLight> flashlight;
    std::optional<float> initialYaw;
    float hearingDistance = 8.0f;
    bool hearingOccluded = false;
};

struct MonitorDefinition {
    std::uint32_t id;
    Vec3 position;
    Vec3 direction;
    float halfAngle;
    float range;
    bool enabled;
};

struct MonitorSwitch {
    ObjectId entity;
    std::uint32_t monitor;
    float seconds;
};

struct CoverTrack {
    ObjectId entity;
    float minX;
    float maxX;
};

struct LookTransition {
    std::string from;
    std::string to;
    Vec3 axis;
};

struct LevelRegion {
    std::string name;
    PlayerSpawn spawn;
    std::vector<ObjectId> geometry;
    std::vector<Transform> bounds;
    std::vector<std::uint32_t> lights;
    std::vector<std::uint32_t> monitors;
    std::optional<Transform> moonBounds;
    bool transition = false;
    std::optional<RegionLook> look;
    std::optional<LookTransition> lookTransition;
};

struct LevelDefinition {
    SceneBoxes boxes;
    SceneLight light;
    PlayerSpawn playerSpawn;
    ObjectId objective;
    std::optional<ObjectId> caseSwitch;
    Transform exit;
    std::vector<GuardRoute> guards;
    std::vector<MonitorDefinition> monitors;
    std::vector<MonitorSwitch> switches;
    std::vector<CoverTrack> coverTracks;
    std::optional<SceneLight> moon;
    std::optional<WallLamp> accent;
    std::vector<LevelRegion> regions;
    std::vector<SceneLight> regionalLights;
    bool protectedLights = false;
};

LevelDefinition loadLevel(const std::filesystem::path& path, const std::string& name);
}

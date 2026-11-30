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
};

struct LevelDefinition {
    SceneBoxes boxes;
    SceneLight light;
    PlayerSpawn playerSpawn;
    ObjectId objective;
    Transform exit;
    std::vector<GuardRoute> guards;
};

LevelDefinition loadLevel(const std::filesystem::path& path, const std::string& name);
}

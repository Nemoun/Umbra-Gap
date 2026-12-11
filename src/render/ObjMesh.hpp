#pragma once

#include "../math/Vec3.hpp"

#include <array>
#include <filesystem>
#include <vector>

namespace umbra {
struct ObjVertex {
    Vec3 position;
    Vec3 normal;
    Vec3 faceNormal;
    std::array<float, 2> uv{};
};

std::vector<ObjVertex> readObj(const std::filesystem::path& path);
}

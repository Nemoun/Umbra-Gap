#include "../src/render/ObjMesh.hpp"

#include <cmath>
#include <cstdio>
#include <map>
#include <tuple>

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const std::filesystem::path models(argv[1]);
    for (const std::string name : {"arch", "vase", "hood", "cap", "jacket", "sleeve"}) {
        std::map<std::tuple<float, float, float>, umbra::Vec3> firstNormal;
        bool curved = false;
        bool rimCrease = false;
        for (const auto& vertex : umbra::readObj(models / (name + ".obj"))) {
            const auto p = vertex.position;
            const auto n = vertex.normal;
            const auto f = vertex.faceNormal;
            if (std::abs(std::hypot(n.x, n.y, n.z) - 1.0f) > 0.0001f) return 1;
            if (name != "vase" || (p.y > 0.08f && p.y < 0.65f)) {
                curved |= std::hypot(n.x - f.x, n.y - f.y, n.z - f.z) > 0.02f;
            }
            const auto first = firstNormal.emplace(std::make_tuple(p.x, p.y, p.z), n).first->second;
            rimCrease |= p.y > 0.94f && first.x*n.x + first.y*n.y + first.z*n.z < 0.75f;
        }
        if (curved != (name != "arch") || (name == "vase" && !rimCrease)) {
            std::fprintf(stderr, "Unexpected surface normals on %s\n", name.c_str());
            return 1;
        }
    }
}

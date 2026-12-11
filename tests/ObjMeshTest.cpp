#include "../src/render/ObjMesh.hpp"

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <map>
#include <tuple>

int main(int argc, char** argv) {
    if (argc==3 && std::string(argv[2])=="--imported") {
        const std::filesystem::path folder(argv[1]);
        int count=0;
        for (const auto& entry : std::filesystem::directory_iterator(folder)) {
            if (entry.path().extension()!=".obj") continue;
            const auto vertices=umbra::readObj(entry.path());
            const auto atBottom=std::min_element(vertices.begin(),vertices.end(),
                [](const auto& a,const auto& b) { return a.position.y<b.position.y; });
            if (vertices.size()%3 || vertices.size()/3>2000 || std::abs(atBottom->position.y)>.0001f) {
                std::fprintf(stderr,"Invalid geometry budget or origin: %s\n",entry.path().string().c_str());
                return 1;
            }
            for (const auto& vertex : vertices) {
                const auto& n=vertex.normal;
                if (!(vertex.uv[0]>0 && vertex.uv[0]<1 && vertex.uv[1]==.5f) ||
                    std::abs(std::hypot(n.x,n.y,n.z)-1.0f)>.0001f) return 1;
            }
            ++count;
        }
        return count>=28 && count<=30 ? 0 : 1;
    }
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

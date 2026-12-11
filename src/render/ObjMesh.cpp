#include "ObjMesh.hpp"

#include <charconv>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace umbra {
std::vector<ObjVertex> readObj(const std::filesystem::path& path) {
    std::ifstream file(path);
    const auto fail = [&]() { return std::runtime_error("Invalid museum OBJ: " + path.u8string()); };
    if (!file) throw fail();
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<std::array<float, 2>> uvs;
    std::vector<ObjVertex> vertices;
    const auto indexOf = [&](const std::string& token, std::size_t count) {
        int value = 0;
        const auto end = token.data() + token.size();
        const auto result = std::from_chars(token.data(), end, value);
        if (result.ec != std::errc{} || result.ptr != end || !value) throw fail();
        const auto index = value > 0 ? value - 1LL : static_cast<long long>(count) + value;
        if (index < 0 || static_cast<std::size_t>(index) >= count) throw fail();
        return static_cast<std::size_t>(index);
    };
    std::string line;
    // Museum polygons are convex. Each corner may select its own shading normal.
    while (std::getline(file, line)) {
        std::istringstream row(line);
        std::string tag;
        row >> tag;
        if (tag == "v" || tag == "vn") {
            Vec3 point;
            if (!(row >> point.x >> point.y >> point.z) ||
                !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) throw fail();
            if (tag == "vn") {
                const float length = std::hypot(point.x, point.y, point.z);
                if (!std::isfinite(length) || length <= 0.0f) throw fail();
                normals.push_back({point.x / length, point.y / length, point.z / length});
            } else {
                positions.push_back(point);
            }
        } else if (tag == "vt") {
            std::array<float, 2> uv;
            if (!(row >> uv[0] >> uv[1]) || !std::isfinite(uv[0]) || !std::isfinite(uv[1])) throw fail();
            uvs.push_back(uv);
        } else if (tag == "f") {
            std::vector<std::size_t> face;
            std::vector<std::size_t> cornerNormals;
            std::vector<std::array<float, 2>> cornerUvs;
            std::string token;
            while (row >> token && token.front() != '#') {
                const auto slash = token.find('/');
                const auto second = slash == token.npos ? token.npos : token.find('/', slash + 1);
                face.push_back(indexOf(token.substr(0, slash), positions.size()));
                const auto uv = slash == token.npos ? std::string{} : token.substr(slash+1,
                    second == token.npos ? second : second-slash-1);
                cornerUvs.push_back(uv.empty() ? std::array<float, 2>{} : uvs[indexOf(uv,uvs.size())]);
                cornerNormals.push_back(second == token.npos ? normals.size() :
                                        indexOf(token.substr(second + 1), normals.size()));
            }
            if (face.size() < 3) throw fail();
            const Vec3 a = positions[face[0]];
            for (std::size_t i = 2; i < face.size(); ++i) {
                const Vec3 b = positions[face[i - 1]];
                const Vec3 c = positions[face[i]];
                const Vec3 ab{b.x - a.x, b.y - a.y, b.z - a.z};
                const Vec3 ac{c.x - a.x, c.y - a.y, c.z - a.z};
                const Vec3 cross{ab.y * ac.z - ab.z * ac.y, ab.z * ac.x - ab.x * ac.z,
                                 ab.x * ac.y - ab.y * ac.x};
                const float length = std::hypot(cross.x, cross.y, cross.z);
                if (length <= 1e-7f) throw fail();
                const Vec3 normal{cross.x / length, cross.y / length, cross.z / length};
                for (const auto corner : {std::size_t{0}, i - 1, i}) {
                    const auto n = cornerNormals[corner];
                    vertices.push_back({positions[face[corner]], n == normals.size() ? normal : normals[n], normal, cornerUvs[corner]});
                }
            }
        }
    }
    if (vertices.empty()) throw fail();
    return vertices;
}
}

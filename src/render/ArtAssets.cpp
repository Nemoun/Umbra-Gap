#include "ArtAssets.hpp"

#include "../math/Vec3.hpp"

#include <GL/glew.h>

#include <cmath>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace umbra {
namespace {
struct Vertex {
    Vec3 position;
    Vec3 normal;
};

std::vector<Vertex> readObj(const std::filesystem::path& path) {
    std::ifstream file(path);
    const auto fail = [&]() { return std::runtime_error("Invalid museum OBJ: " + path.u8string()); };
    if (!file) throw fail();
    std::vector<Vec3> positions;
    std::vector<Vertex> vertices;
    std::string line;
    // The authored assets use position-only OBJ with convex planar faces.
    while (std::getline(file, line)) {
        std::istringstream row(line);
        std::string tag;
        row >> tag;
        if (tag == "v") {
            Vec3 point;
            if (!(row >> point.x >> point.y >> point.z) ||
                !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) throw fail();
            positions.push_back(point);
        } else if (tag == "f") {
            std::vector<std::size_t> face;
            std::size_t index;
            while (row >> index) {
                if (index == 0 || index > positions.size()) throw fail();
                face.push_back(index - 1);
            }
            if (!row.eof() || face.size() < 3) throw fail();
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
                vertices.insert(vertices.end(), {{a, normal}, {b, normal}, {c, normal}});
            }
        }
    }
    if (vertices.empty()) throw fail();
    return vertices;
}

GLuint loadTexture(const std::filesystem::path& path, bool srgb) {
    std::ifstream file(path, std::ios::binary);
    std::array<unsigned char, 18> header{};
    file.read(reinterpret_cast<char*>(header.data()), header.size());
    const int width = header[12] | (header[13] << 8);
    const int height = header[14] | (header[15] << 8);
    const auto fail = [&]() { return std::runtime_error("Invalid museum TGA: " + path.u8string()); };
    if (!file || header[0] || header[1] || header[2] != 2 || header[16] != 24 || header[17] != 0 ||
        width < 1 || height < 1 || width > 2048 || height > 2048) throw fail();
    std::vector<unsigned char> image(static_cast<std::size_t>(width) * height * 3);
    if (!file.read(reinterpret_cast<char*>(image.data()), image.size())) throw fail();

    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8 : GL_RGB8,
                 width, height, 0, GL_BGR, GL_UNSIGNED_BYTE, image.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    return texture;
}

constexpr struct Surface {
    float roughness;
    float metalness;
    float tileScale;
    float relief;
} surfaces[] = {
    {1.00f, 0.00f, 1.00f, 0.0f},   // Graybox
    {0.31f, 0.00f, 1.02f, 0.35f},  // Marble
    {0.78f, 0.00f, 0.36f, 0.37f},  // Limestone
    {0.88f, 0.00f, 0.55f, 0.28f},  // Plaster
    {0.38f, 0.75f, 2.10f, 0.18f},  // Brass
    {0.49f, 0.66f, 2.10f, 0.26f},  // Steel
    {0.69f, 0.00f, 1.02f, 0.49f},  // Timber
    {0.13f, 0.00f, 1.00f, 0.00f},  // Glass
    {0.91f, 0.00f, 4.00f, 0.19f},  // Charcoal fabric
    {0.88f, 0.00f, 4.00f, 0.27f},  // Uniform
    {0.24f, 0.00f, 2.00f, 0.25f},  // Porcelain
    {0.71f, 0.00f, 3.00f, 0.19f},  // Leather
    {0.72f, 0.12f, 0.42f, 0.0f},   // Slate
    {0.98f, 0.00f, 0.64f, 0.0f},   // Yew
    {0.81f, 0.00f, 0.66f, 0.15f},  // Sandstone
    {0.56f, 0.00f, 1.00f, 0.00f},  // Amber lantern and window panes
    {0.93f, 0.00f, 3.00f, 0.14f},  // Scarf
};
static_assert(std::size(surfaces) == materialNames.size());
}

ArtAssets::~ArtAssets() {
    for (const auto& mesh : meshes_) {
        glDeleteVertexArrays(1, &mesh.array);
        glDeleteBuffers(1, &mesh.buffer);
    }
    for (const auto& material : materials_) {
        glDeleteTextures(1, &material.albedo);
        glDeleteTextures(1, &material.normal);
    }
}

void ArtAssets::drawMesh(MeshKind kind) const {
    const auto index = static_cast<std::size_t>(kind);
    auto& mesh = meshes_[index];
    if (!mesh.array) {
        const auto vertices = readObj(root_ / "models" / (std::string(meshNames[index]) + ".obj"));
        glGenVertexArrays(1, &mesh.array);
        glGenBuffers(1, &mesh.buffer);
        glBindVertexArray(mesh.array);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.buffer);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                              reinterpret_cast<const void*>(offsetof(Vertex, normal)));
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(2);
        mesh.vertices = static_cast<int>(vertices.size());
    }
    glBindVertexArray(mesh.array);
    glDrawArrays(GL_TRIANGLES, 0, mesh.vertices);
}

const ArtAssets::Material& ArtAssets::material(MaterialKind kind) const {
    const auto index = static_cast<std::size_t>(kind);
    auto& material = materials_[index];
    if (!material.normal) {
        const auto root = root_ / "textures";
        const std::string name = materialNames[index];
        if (!material.albedo) material.albedo = loadTexture(root / (name + ".tga"), true);
        material.normal = loadTexture(root / (name + "-normal.tga"), false);
        const auto& surface = surfaces[index];
        material.roughness = surface.roughness;
        material.metalness = surface.metalness;
        material.tileScale = surface.tileScale;
        material.relief = surface.relief;
    }
    return material;
}
}

#include "ArtAssets.hpp"

#include "ObjMesh.hpp"

#include <GL/glew.h>

#include <cstddef>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace umbra {
namespace {
struct Image {
    int width;
    int height;
    int channels;
    std::vector<unsigned char> pixels;
};

Image readTga(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::array<unsigned char, 18> header{};
    file.read(reinterpret_cast<char*>(header.data()), header.size());
    const int width = header[12] | (header[13] << 8);
    const int height = header[14] | (header[15] << 8);
    const auto fail = [&]() { return std::runtime_error("Invalid museum TGA: " + path.u8string()); };
    if (!file || header[0] || header[1] || header[2] != 2 || !((header[16] == 24 && header[17] == 0) || (header[16] == 32 && header[17] == 8)) ||
        width < 1 || height < 1 || width > 2048 || height > 2048) throw fail();
    std::vector<unsigned char> image(static_cast<std::size_t>(width) * height * (header[16] / 8));
    if (!file.read(reinterpret_cast<char*>(image.data()), image.size())) throw fail();

    return {width, height, header[16] / 8, std::move(image)};
}

GLuint loadTexture(const std::filesystem::path& path, bool srgb) {
    const auto image = readTga(path);
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8 : (image.channels == 4 ? GL_RGBA8 : GL_RGB8),
                 image.width, image.height, 0, image.channels == 4 ? GL_BGRA : GL_BGR, GL_UNSIGNED_BYTE, image.pixels.data());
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
    {0.55f, 0.04f, 1.25f, 0.15f},  // Lacquered gallery panel
    {0.88f, 0.00f, 1.60f, 0.22f},  // Workshop canvas
    {0.79f, 0.00f, 1.00f, 0.00f},  // Printed exhibition card
    {0.83f, 0.00f, 1.00f, 0.00f},  // Freight stencil
    {0.48f, 0.66f, 2.10f, 0.12f},  // Satin bell body
    {0.72f, 0.00f, 1.00f, 0.0f},   // Night tile
    {0.86f, 0.00f, 1.00f, 0.0f},   // Night panel
    {0.78f, 0.00f, 1.00f, 0.0f},   // Night wood
};
static_assert(std::size(surfaces) == materialNames.size());
}

unsigned int ArtAssets::galleryEnvironment() const {
    if (environment_) return environment_;
    constexpr std::array names{"px", "nx", "py", "ny", "pz", "nz"};
    constexpr int size = 128;
    glGenTextures(1, &environment_);
    glBindTexture(GL_TEXTURE_CUBE_MAP, environment_);
    for (unsigned int face = 0; face < names.size(); ++face) {
        const auto image = readTga(root_ / "textures" / (std::string("gallery-") + names[face] + ".tga"));
        if (image.width != size || image.height != 2 * size - 1 || image.channels != 3)
            throw std::runtime_error("Invalid gallery environment atlas");
        glPixelStorei(GL_UNPACK_ROW_LENGTH, size);
        for (int side = size, level = 0; side >= 1; side /= 2, ++level) {
            const auto* pixels = image.pixels.data() + 2 * (size - side) * size * 3;
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, level, GL_SRGB8, side, side,
                         0, GL_BGR, GL_UNSIGNED_BYTE, pixels);
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    for (auto axis : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R})
        glTexParameteri(GL_TEXTURE_CUBE_MAP, axis, GL_CLAMP_TO_EDGE);
    return environment_;
}

ArtAssets::~ArtAssets() {
    glDeleteTextures(1, &environment_);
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
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(ObjVertex), vertices.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ObjVertex), nullptr);
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(ObjVertex),
                              reinterpret_cast<const void*>(offsetof(ObjVertex, normal)));
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(ObjVertex),
                              reinterpret_cast<const void*>(offsetof(ObjVertex, faceNormal)));
        glEnableVertexAttribArray(3);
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
        const std::string name = kind == MaterialKind::SatinBrass ? "brass" : materialNames[index];
        if (!material.albedo) material.albedo = loadTexture(root / (name + ".tga"), true);
        const bool printed = kind == MaterialKind::ExhibitLabel || kind == MaterialKind::FreightLabel;
        const bool flat = kind == MaterialKind::NightTile || kind == MaterialKind::NightPanel ||
                          kind == MaterialKind::NightWood;
        material.normal = loadTexture(root / (printed || flat ? "amber-normal.tga" : name + "-normal.tga"), false);
        const auto& surface = surfaces[index];
        material.roughness = surface.roughness;
        material.metalness = surface.metalness;
        material.tileScale = surface.tileScale;
        material.relief = surface.relief;
    }
    return material;
}
}

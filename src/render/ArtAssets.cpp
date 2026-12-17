#include "ArtAssets.hpp"

#include "ObjMesh.hpp"

#include <GL/glew.h>

#include <algorithm>
#include <cstddef>
#include <cmath>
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
    {0.56f, 0.00f, 1.00f, 0.72f},  // Gallery stone and recessed grout
    {0.68f, 0.00f, 0.82f, 0.62f},  // Outdoor paving between the lawns
    {0.49f, 0.00f, 0.25f, 0.83f},  // Four metres of staggered gallery stone
    {0.63f, 0.00f, 0.25f, 0.77f},  // Workshop floorboards
    {0.79f, 0.00f, 0.25f, 0.81f},  // Loading bay concrete
    {0.72f, 0.00f, 0.25f, 0.67f},  // Outdoor stone and lawn
};
static_assert(std::size(surfaces) == materialNames.size());
}

#ifdef UMBRA_TEST_BUILD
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

#endif

// Static linear HDR light cards. The cubemap axes are world-aligned and
// independent of the camera. Never bake moving actors or security beams.
unsigned int ArtAssets::regionalEnvironment(Environment kind) const {
    auto& texture = regionalEnvironments_.at(static_cast<std::size_t>(kind));
    if (texture) return texture;
    constexpr int size = 128;
    const auto sample = [kind](float x, float y, float z) -> Vec3 {
        const float angle = std::atan2(z, x);
        const float height = y / std::sqrt(x*x + z*z);
        const auto stripe = [&](int count, float phase) {
            const float cycle = count * angle / 6.2831853f + phase;
            return std::abs(cycle - std::round(cycle));
        };
        if (height < -.32f) return {.019f, .021f, .027f};
        if (kind == Environment::Garden) {
            if (height > .18f + .08f*std::cos(13*angle) + .04f*std::sin(31*angle)) {
                const float horizon = 1.f / (1.f + height*height);
                return {.052f + .15f*horizon, .06f + .13f*horizon, .21f + .21f*horizon};
            }
            if (stripe(6,.15f) < .035f && height > .01f && height < .14f) return {1.7f,.78f,.24f};
            return {.015f,.045f,.049f};
        }
        if (kind == Environment::Freight) {
            if (std::abs(x) < .14f*y && height > .58f && stripe(4,0) > .013f)
                return {.82f,1.08f,1.42f};
            if (stripe(8,0) < .095f && height > .14f && height < .31f) return {.38f,.53f,.81f};
            return {.033f,.05f,.09f};
        }
        const bool studio = kind == Environment::Studio;
        const float panel = stripe(studio ? 6 : 8, studio ? .31f : .08f);
        const float top = studio ? .48f : .77f;
        if (panel < .21f && panel > .018f && height > .035f && height < top &&
            std::abs(height - top*.61f) > .021f) {
            if (studio) return {1.35f,.86f,.41f};
            return z > 0 ? Vec3{.63f,1.01f,1.21f} : Vec3{1.26f,.79f,.33f};
        }
        if (height > .96f && height < 1.03f) return {.6f,.39f,.17f};
        return studio ? Vec3{.092f,.048f,.019f} : Vec3{.017f,.056f,.06f};
    };
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texture);
    std::vector<Vec3> pixels(size * size);
    for (int face = 0; face < 6; ++face) {
        for (int row = 0; row < size; ++row) {
            for (int col = 0; col < size; ++col) {
                const float u = (col + .5f) * (2.f / size) - 1.f;
                const float v = (row + .5f) * (2.f / size) - 1.f;
                const Vec3 directions[] = {{1,-v,-u}, {-1,-v,u}, {u,1,v}, {u,-1,-v}, {u,-v,1}, {-u,-v,-1}};
                const auto d = directions[face];
                pixels[row*size + col] = sample(d.x, d.y, d.z);
            }
        }
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RGB16F, size, size, 0,
                     GL_RGB, GL_FLOAT, pixels.data());
    }
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    for (auto axis : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R})
        glTexParameteri(GL_TEXTURE_CUBE_MAP, axis, GL_CLAMP_TO_EDGE);
    return texture;
}

ArtAssets::~ArtAssets() {
    glDeleteTextures(static_cast<GLsizei>(regionalEnvironments_.size()), regionalEnvironments_.data());
    glDeleteTextures(1, &environment_);
    for (const auto& mesh : meshes_) {
        glDeleteVertexArrays(1, &mesh.array);
        glDeleteBuffers(1, &mesh.buffer);
    }
    for (const auto& material : materials_) {
        glDeleteTextures(1, &material.albedo);
        glDeleteTextures(1, &material.normal);
    }
    for (const auto& entry : decorations_) {
        glDeleteVertexArrays(1,&entry.second.array);
        glDeleteBuffers(1,&entry.second.buffer);
    }
    glDeleteBuffers(1,&instances_);
    glDeleteTextures(1,&decorationPalette_);
    glDeleteTextures(1,&surfaceLayers_);
}

void ArtAssets::loadMesh(Mesh& mesh, const std::filesystem::path& file, bool normalizeBounds) const {
    auto vertices=readObj(file);
    if (normalizeBounds) {
        Vec3 lo=vertices.front().position, hi=lo;
        for (const auto& vertex : vertices) {
            const auto p=vertex.position;
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
        const Vec3 center{(hi.x+lo.x)*.5f,(hi.y+lo.y)*.5f,(hi.z+lo.z)*.5f};
        const Vec3 half{std::max(.001f,(hi.x-lo.x)*.5f),std::max(.001f,(hi.y-lo.y)*.5f),std::max(.001f,(hi.z-lo.z)*.5f)};
        for (auto& vertex : vertices) {
            vertex.position={(vertex.position.x-center.x)/half.x,(vertex.position.y-center.y)/half.y,
                             (vertex.position.z-center.z)/half.z};
            vertex.normal={vertex.normal.x*half.x,vertex.normal.y*half.y,vertex.normal.z*half.z};
            vertex.faceNormal={vertex.faceNormal.x*half.x,vertex.faceNormal.y*half.y,vertex.faceNormal.z*half.z};
        }
    }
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
    glVertexAttribPointer(4,2,GL_FLOAT,GL_FALSE,sizeof(ObjVertex),reinterpret_cast<const void*>(offsetof(ObjVertex,uv)));
    glEnableVertexAttribArray(4);
    mesh.vertices = static_cast<int>(vertices.size());
}

void ArtAssets::drawMesh(MeshKind kind) const {
    const auto index = static_cast<std::size_t>(kind);
    auto& mesh = meshes_[index];
    if (!mesh.array) loadMesh(mesh,root_ / "models" / (std::string(meshNames[index]) + ".obj"),false);
    glBindVertexArray(mesh.array);
    glDrawArrays(GL_TRIANGLES, 0, mesh.vertices);
}

unsigned int ArtAssets::surfaceLayers() const {
    if (surfaceLayers_) return surfaceLayers_;
    // Layer IDs in forward/cube.frag. All four channels are linear data.
    constexpr std::array names{"Marble012", "Plaster002", "Wood067", "WoodFloor043", "Concrete031",
        "Concrete044D", "Concrete046", "Metal010", "PavingStones111", "Grass007", "Ground103",
        "Gravel043", "sandy_gravel_02", "sandstone_cracks"};
    glGenTextures(1, &surfaceLayers_);
    glBindTexture(GL_TEXTURE_2D_ARRAY, surfaceLayers_);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, 512, 512, names.size(), 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
    for (std::size_t i = 0; i < names.size(); ++i) {
        const auto path = root_ / "textures/pbr" / (std::string(names[i]) + ".tga");
        const auto image = readTga(path);
        if (image.width != 512 || image.height != 512 || image.channels != 4)
            throw std::runtime_error("Invalid PBR layer: " + path.u8string());
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, static_cast<int>(i), 512, 512, 1,
                        GL_BGRA, GL_UNSIGNED_BYTE, image.pixels.data());
    }
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return surfaceLayers_;
}

unsigned int ArtAssets::decorationPalette() const {
    if (!decorationPalette_) {
        decorationPalette_=loadTexture(root_ / "textures/imported/p4-palette.tga",true);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    }
    return decorationPalette_;
}

void ArtAssets::drawDecoration(const std::string& name, const std::vector<Instance>& instances) const {
    auto& mesh = decorations_[name];
    if (!mesh.array) {
        const bool fountainPart = name == "fountain-water" || name == "fountain-basin";
        const auto folder=root_ / "models" / (name=="bevel" || name=="grass-tuft" || name=="moon-portal" ||
            name=="gallery-trim" || name.rfind("trim-",0)==0 || fountainPart ? "" : "imported");
        loadMesh(mesh,folder / (name+".obj"),!fountainPart);
    }
    if (!instances_) glGenBuffers(1,&instances_);
    glBindVertexArray(mesh.array);
    glBindBuffer(GL_ARRAY_BUFFER,instances_);
    glBufferData(GL_ARRAY_BUFFER,instances.size()*sizeof(Instance),instances.data(),GL_STREAM_DRAW);
    glVertexAttribPointer(5,3,GL_FLOAT,GL_FALSE,sizeof(Instance),nullptr);
    glVertexAttribPointer(6,3,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<const void*>(offsetof(Instance,halfSize)));
    glVertexAttribPointer(7,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<const void*>(offsetof(Instance,orient)));
    for (GLuint attribute=5; attribute<=7; ++attribute) {
        glEnableVertexAttribArray(attribute);
        glVertexAttribDivisor(attribute,1);
    }
    glDrawArraysInstanced(GL_TRIANGLES,0,mesh.vertices,static_cast<GLsizei>(instances.size()));
}

const ArtAssets::Material& ArtAssets::material(MaterialKind kind) const {
    const auto index = static_cast<std::size_t>(kind);
    auto& material = materials_[index];
    if (!material.normal) {
        const auto root = root_ / "textures";
        const std::string name = kind == MaterialKind::SatinBrass ? "brass" :
            kind == MaterialKind::CourtyardGround ? "gallery-tile" :
            kind == MaterialKind::GardenPath ? "gallery-ashlar" : materialNames[index];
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

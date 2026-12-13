#pragma once

#include "../scene/Appearance.hpp"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace umbra {
class ArtAssets {
public:
    struct Material {
        unsigned int albedo = 0;
        unsigned int normal = 0;
        float roughness = 1.0f;
        float metalness = 0.0f;
        float tileScale = 1.0f;
        float relief = 0.0f;
    };

    explicit ArtAssets(const std::filesystem::path& root) : root_(root) {}
    ~ArtAssets();
    ArtAssets(const ArtAssets&) = delete;
    ArtAssets& operator=(const ArtAssets&) = delete;

    unsigned int regionalEnvironment(Environment kind) const;
    unsigned int galleryEnvironment() const;
    void drawMesh(MeshKind kind) const;
    struct Instance {
        Vec3 center;
        Vec3 halfSize;
        std::array<float,4> orient; // cos yaw, sin yaw, palette row, swatch override
    };
    void drawDecoration(const std::string& name, const std::vector<Instance>& instances) const;
    unsigned int decorationPalette() const;
    unsigned int surfaceLayers() const;
    const Material& material(MaterialKind kind) const;

private:
    struct Mesh {
        unsigned int array = 0;
        unsigned int buffer = 0;
        int vertices = 0;
    };
    void loadMesh(Mesh& mesh, const std::filesystem::path& file, bool normalizeBounds) const;
    std::filesystem::path root_;
    mutable std::array<unsigned int, environmentNames.size()> regionalEnvironments_{};
    mutable unsigned int environment_ = 0;
    mutable std::array<Mesh, meshNames.size()> meshes_{};
    mutable std::array<Material, materialNames.size()> materials_{};
    mutable std::unordered_map<std::string,Mesh> decorations_;
    mutable unsigned int instances_ = 0;
    mutable unsigned int surfaceLayers_ = 0;
    mutable unsigned int decorationPalette_ = 0;
};
}

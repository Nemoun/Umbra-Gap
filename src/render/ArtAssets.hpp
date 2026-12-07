#pragma once

#include "../scene/Appearance.hpp"

#include <filesystem>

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

    unsigned int galleryEnvironment() const;
    void drawMesh(MeshKind kind) const;
    const Material& material(MaterialKind kind) const;

private:
    struct Mesh {
        unsigned int array = 0;
        unsigned int buffer = 0;
        int vertices = 0;
    };
    std::filesystem::path root_;
    mutable unsigned int environment_ = 0;
    mutable std::array<Mesh, meshNames.size()> meshes_{};
    mutable std::array<Material, materialNames.size()> materials_{};
};
}

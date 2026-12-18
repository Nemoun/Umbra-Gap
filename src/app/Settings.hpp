#pragma once

#include <filesystem>

namespace umbra {
struct Settings {
    bool ambientOcclusion = true, bloom = true, volumetric = true, outline = true;
    bool fullscreen = false, sound = true, vignette = true, shake = true;
    int sensitivity = 100, hudScale = 100;

    static std::filesystem::path localPath();
    static Settings load(const std::filesystem::path& file);
    bool save(const std::filesystem::path& file) const;
};
}

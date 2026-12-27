#pragma once

#include <filesystem>

namespace umbra {
struct EnvironmentOptions {
    bool moths = true, fireflies = true, dust = true, leaves = true, fountain = true;
    bool wind = true, scatter = true, dragDust = true;
    bool grading = true, moonDust = true, exhibitGlow = true;
    bool opening = true, departure = true, ambience = true;
};

struct Settings {
    EnvironmentOptions environment;
    bool ambientOcclusion = true, bloom = true, volumetric = true, outline = true;
    bool fullscreen = false, sound = true, vignette = true, shake = true;
    int sensitivity = 100, hudScale = 100;

    static std::filesystem::path localPath();
    static Settings load(const std::filesystem::path& file);
    bool save(const std::filesystem::path& file) const;
};
}

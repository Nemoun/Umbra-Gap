#include "Settings.hpp"

#include <nlohmann/json.hpp>
#include <windows.h>
#include <shlobj.h>

#include <fstream>

namespace umbra {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(EnvironmentOptions, moths, fireflies, dust, leaves, fountain, wind, scatter, dragDust,
                                             grading, moonDust, exhibitGlow, opening, departure, ambience)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Settings, environment, ambientOcclusion, bloom, volumetric,
    outline, fullscreen, sound, vignette, shake, sensitivity, hudScale)

std::filesystem::path Settings::localPath() {
    wchar_t path[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path))) return {};
    return std::filesystem::path(path) / "UmbraGap" / "settings.json";
}

Settings Settings::load(const std::filesystem::path& file) {
    std::ifstream stream(file);
    if (!stream) return {};
    try {
        auto settings = nlohmann::json::parse(stream).get<Settings>();
        if (settings.sensitivity < 50 || settings.sensitivity > 200) settings.sensitivity = 100;
        if (settings.hudScale < 80 || settings.hudScale > 130) settings.hudScale = 100;
        return settings;
    } catch (const nlohmann::json::exception&) {
        return {};
    }
}

bool Settings::save(const std::filesystem::path& file) const {
    if (file.empty()) return false;
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    if (error) return false;
    auto pending = file;
    pending += ".tmp";
    std::ofstream stream(pending);
    stream << nlohmann::json(*this).dump(2);
    stream.close();
    if (!stream) return false;
    std::filesystem::rename(pending, file, error);
    return !error;
}
}

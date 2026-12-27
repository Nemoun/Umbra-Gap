#pragma once

#include "../math/Vec3.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

namespace umbra {
enum class Cue { Night, Fountain, Monitor, Bell, Glass, Shutdown, Warning, Online,
                 Lift, Pickup, Caught, Escape, Step, Boot, Count };

class GameAudio {
public:
    GameAudio();
    ~GameAudio();
    void load(const std::filesystem::path& directory);
    bool open();
    void reset();
    void configure(bool sound, bool ambience);
    void play(Cue cue, float gain = 1);
    void listen(std::string_view region, Vec3 position, float monitorGain, bool inWorld);
    void pump(bool paused);
    void render(short* samples, int count);
    static float attenuation(Vec3 listener, Vec3 source, float range);

private:
    struct Output;
    std::unique_ptr<Output> output_;
    using Clip = std::vector<short>;
    std::array<Clip,static_cast<int>(Cue::Count)> clips_;
    struct Voice {
        const Clip* clip = nullptr;
        std::size_t offset = 0;
        float echo = 0, gain = 1;
    };
    std::array<Voice,12> voices_{};
    struct Loop {
        std::size_t offset = 0;
        float gain = 0, target = 0;
    };
    std::array<Loop,static_cast<int>(Cue::Bell)> loops_{};
    bool enabled_ = true, ambient_ = true;
    float room_ = 0;
};
}

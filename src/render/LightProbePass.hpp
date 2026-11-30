#pragma once

#include "ShaderProgram.hpp"
#include "SpotlightUniforms.hpp"
#include "../gameplay/LightExposure.hpp"

#include <array>
#include <cstdint>
#include <optional>

struct __GLsync;

namespace umbra {
struct SceneSnapshot;

class LightProbePass {
public:
    explicit LightProbePass(const std::filesystem::path& assetRoot);
    ~LightProbePass();
    LightProbePass(const LightProbePass&) = delete;
    LightProbePass& operator=(const LightProbePass&) = delete;

    bool submit(const SceneSnapshot& scene, const Spotlight& spotlight,
                const ProbePoints* groups, int count);
    std::optional<LightProbeResult> poll(std::uint64_t generation, std::uint64_t frame);

private:
    struct Slot {
        unsigned int buffer = 0;
        __GLsync* fence = nullptr;
        std::uint64_t frame = 0;
        std::uint64_t generation = 0;
        int count = 0;
    };

    ShaderProgram shader_;
    SpotlightUniforms lightUniforms_;
    int pointsLocation_;
    unsigned int framebuffer_ = 0;
    unsigned int colorTexture_ = 0;
    std::array<Slot, 2> slots_;
};
}

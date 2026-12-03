#pragma once

#include "../scene/SceneSnapshot.hpp"

#include <array>
#include <optional>

namespace umbra {
class CollisionWorld;
using ProbePoints = std::array<Vec3, 3>;
inline constexpr int maxProbeGroups = 3;
inline constexpr float spotlightNearPlane = 0.20f;

struct ProbeExposure {
    std::array<float, 3> points{};
    float total() const;
};

struct LightProbeResult {
    std::uint64_t frame = 0;
    std::uint64_t generation = 0;
    std::uint64_t latencyFrames = 0;
    int count = 0;
    std::array<ProbeExposure, maxProbeGroups> exposures{};
};

ProbePoints playerProbePoints(const Transform& player, Vec3 lightPosition);
ProbePoints lightProbePoints(const Transform& player, const SceneLight& light);
ProbeExposure sampleCpuExposure(const SceneSnapshot& scene, const ProbePoints& points);
ProbeExposure sampleCpuExposure(const SceneLight& light, const CollisionWorld& collision,
                                const ProbePoints& points);
ProbeExposure sampleCpuExposure(const SceneLights& lights, const CollisionWorld& collision,
                                const Transform& player);

struct ExposureComparison {
    LightProbeResult gpu;
    ProbeExposure cpu;
};

class PlayerExposure {
public:
    void update(const SceneSnapshot& scene, const Transform& player,
                const std::optional<LightProbeResult>& ready);
    const ProbeExposure& selected() const;
    bool usesGpu() const;
    const std::optional<ExposureComparison>& comparison() const { return comparison_; }

private:
    static constexpr std::uint64_t maxGpuAge = 2;
    struct CpuSample {
        std::uint64_t frame = 0;
        ProbeExposure exposure;
    };

    std::uint64_t generation_ = 0;
    std::uint64_t frame_ = 0;
    ProbeExposure cpu_;
    std::array<CpuSample, 8> history_{};
    std::optional<ExposureComparison> comparison_;
};
}

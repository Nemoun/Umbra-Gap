#include "LightExposure.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
namespace {
float dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
}

ProbePoints playerProbePoints(const Transform& player, Vec3 lightPosition) {
    const float cosine = std::cos(player.yaw);
    const float sine = std::sin(player.yaw);
    const Vec3 localX{cosine, 0.0f, -sine};
    const Vec3 localZ{sine, 0.0f, cosine};
    const Vec3 toLight{lightPosition.x - player.center.x, 0.0f, lightPosition.z - player.center.z};
    const float lightX = dot(toLight, localX);
    const float lightZ = dot(toLight, localZ);
    constexpr float surfaceOffset = 0.02f;
    const std::array<float, 3> heights{player.center.y + 0.70f * player.halfSize.y,
                                       player.center.y,
                                       player.center.y - 0.76f * player.halfSize.y};
    const float lightY = lightPosition.y - player.center.y;
    if (std::abs(lightX) < player.halfSize.x && std::abs(lightZ) < player.halfSize.z &&
        std::abs(lightY) > player.halfSize.y + surfaceOffset) {
        // For a lamp directly above or below the player, use the exposed cap.
        const float capY = player.center.y + std::copysign(player.halfSize.y + surfaceOffset, lightY);
        ProbePoints points{};
        for (std::size_t i = 0; i < points.size(); ++i) {
            const float fraction = (capY - heights[i]) / (lightPosition.y - heights[i]);
            points[i] = {player.center.x + toLight.x * fraction, capY,
                         player.center.z + toLight.z * fraction};
        }
        return points;
    }

    // Otherwise, place all three heights just outside the side facing the light.
    const bool useX = std::abs(lightX) * player.halfSize.z > std::abs(lightZ) * player.halfSize.x;
    const Vec3 axis = useX ? localX : localZ;
    const float offset = std::copysign((useX ? player.halfSize.x : player.halfSize.z) + surfaceOffset,
                                       useX ? lightX : lightZ);
    const float x = player.center.x + axis.x * offset;
    const float z = player.center.z + axis.z * offset;
    return {{{x, heights[0], z}, {x, heights[1], z}, {x, heights[2], z}}};
}

float ProbeExposure::total() const {
    return 0.25f * points[0] + 0.50f * points[1] + 0.25f * points[2];
}

ProbePoints lightProbePoints(const Transform& player, const SceneLight& light) {
    const Vec3 towardMoon{player.center.x - light.direction.x * light.range,
                         player.center.y - light.direction.y * light.range,
                         player.center.z - light.direction.z * light.range};
    return playerProbePoints(player, light.directional ? towardMoon : light.position);
}

ProbeExposure sampleCpuExposure(const SceneSnapshot& scene, const ProbePoints& points) {
    return sampleCpuExposure(scene.lights[scene.primarySlot()], CollisionWorld(scene.boxes), points);
}

ProbeExposure sampleCpuExposure(const SceneLight& light, const CollisionWorld& collision,
                                const ProbePoints& points) {
    ProbeExposure exposure;
    if (!light.enabled || light.intensity <= 0.0f) {
        return exposure;
    }

    const float directionLength = std::sqrt(dot(light.direction, light.direction));
    const float outerCos = std::cos(light.outerAngle);
    const float innerCos = std::cos(light.innerAngle);
    for (std::size_t i = 0; i < points.size(); ++i) {
        const Vec3 p = points[i];
        if (light.directional) {
            const Vec3 start{p.x - light.direction.x * light.range, p.y - light.direction.y * light.range,
                             p.z - light.direction.z * light.range};
            if (!collision.castSegment(start, p, CollisionMask::Light)) {
                exposure.points[i] = std::min(light.intensity, 1.0f);
            }
            continue;
        }
        const Vec3 fromLight{p.x - light.position.x, p.y - light.position.y, p.z - light.position.z};
        const float distanceSquared = dot(fromLight, fromLight);
        const float distance = std::sqrt(distanceSquared);
        const float depth = dot(fromLight, light.direction) / directionLength;
        if (depth < spotlightNearPlane || distance >= light.range) {
            continue;
        }
        const float t = std::clamp((depth / distance - outerCos) / (innerCos - outerCos), 0.0f, 1.0f);
        if (t == 0.0f || collision.castSegment(light.position, p, CollisionMask::Light, 0.0f, light.source)) {
            continue;
        }
        const float cone = t * t * (3.0f - 2.0f * t);
        const float fade = 1.0f - distance / light.range;
        const float attenuation = fade * fade / (1.0f + 0.09f * distanceSquared);
        exposure.points[i] = std::clamp(light.intensity * attenuation * cone, 0.0f, 1.0f);
    }
    return exposure;
}

ProbeExposure sampleCpuExposure(const SceneLights& lights, const CollisionWorld& collision,
                                const Transform& player) {
    ProbeExposure exposure;
    for (int i = 0; i < maxExposureLights; ++i) {
        const auto& light = lights[i];
        if (!light.enabled || light.intensity <= 0.0f) continue;
        const auto contribution = sampleCpuExposure(light, collision, lightProbePoints(player, light));
        for (std::size_t i = 0; i < exposure.points.size(); ++i) {
            exposure.points[i] = std::min(exposure.points[i] + contribution.points[i], 1.0f);
        }
    }
    return exposure;
}

void PlayerExposure::update(const SceneSnapshot& scene, const Transform& player,
                            const std::optional<LightProbeResult>& ready) {
    if (generation_ != scene.generation) {
        *this = {};
        generation_ = scene.generation;
    }
    frame_ = scene.frame;
    cpu_ = sampleCpuExposure(scene.lights, CollisionWorld(scene.boxes), player);
    history_[frame_ % history_.size()] = {frame_, cpu_};

    if (ready && ready->generation == generation_ && ready->frame < frame_ && ready->count == 1 &&
        (!comparison_ || ready->frame > comparison_->gpu.frame)) {
        const CpuSample& sample = history_[ready->frame % history_.size()];
        if (sample.frame == ready->frame) {
            comparison_ = ExposureComparison{*ready, sample.exposure};
        }
    }
}

bool PlayerExposure::usesGpu() const {
    return comparison_ && frame_ - comparison_->gpu.frame <= maxGpuAge;
}

const ProbeExposure& PlayerExposure::selected() const {
    return usesGpu() ? comparison_->gpu.exposures.front() : cpu_;
}
}

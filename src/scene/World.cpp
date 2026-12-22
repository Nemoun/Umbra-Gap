#include "World.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace umbra {
World::World(LevelDefinition level)
    : initial_(std::move(level)), boxes_(initial_.boxes), regionalLights_(initial_.regionalLights),
      lightEnabled_(initial_.light.enabled) {}

std::size_t World::boxIndex(ObjectId id) const {
    const auto found = std::find_if(boxes_.begin(), boxes_.end(), [id](const SceneBox& box) {
        return box.id == id;
    });
    if (found == boxes_.end()) {
        throw std::out_of_range("Unknown scene object ID");
    }
    return static_cast<std::size_t>(found - boxes_.begin());
}

Transform World::transform(ObjectId id) const {
    return boxes_[boxIndex(id)].transform;
}

void World::setTransform(ObjectId id, const Transform& transform) {
    boxes_[boxIndex(id)].transform = transform;
}

void World::reset() {
    boxes_ = initial_.boxes;
    regionalLights_ = initial_.regionalLights;
    lampBroken_ = false;
    lightEnabled_ = initial_.light.enabled;
    region_.reset();
    ++generation_;
}

void World::reload(LevelDefinition level) {
    SceneBoxes boxes = level.boxes;
    auto regionalLights = level.regionalLights;
    initial_ = std::move(level);
    boxes_ = std::move(boxes);
    regionalLights_ = std::move(regionalLights);
    lampBroken_ = false;
    lightEnabled_ = initial_.light.enabled;
    region_.reset();
    ++generation_;
}

void World::toggleLight() {
    if (!lampBroken_) lightEnabled_ = !lightEnabled_;
}

bool World::breakLight(ObjectId target) {
    if (!initial_.protectedLights && !lampBroken_ && initial_.light.source == target) {
        lampBroken_ = true;
        lightEnabled_ = false;
        return true;
    }
    for (auto& lamp : regionalLights_) {
        if (lamp.breakableFixture != target || lamp.broken) continue;
        lamp.broken = true;
        lamp.enabled = false;
        ++generation_;
        return true;
    }
    return false;
}

std::optional<Vec3> World::breakableLampTarget(ObjectId target) const {
    if (!initial_.protectedLights && !lampBroken_ && initial_.light.source == target) return light().position;
    for (const auto& lamp : regionalLights_) {
        if (lamp.breakableFixture == target && !lamp.broken) return transform(target).center;
    }
    return std::nullopt;
}

SceneLight World::light() const {
    SceneLight light = initial_.light;
    light.position = transform(*light.source).center;
    light.enabled = lightEnabled_;
    return light;
}

SceneLights World::lights() const {
    SceneLights lights{light()};
    if (initial_.moon) {
        lights[1] = *initial_.moon;
    }
    return lights;
}

bool World::updateRegion(Vec3 feet) {
    regionSample_ = feet;
    const auto* next = regionAt(feet);
    if (!next || next == region()) return false;
    region_ = static_cast<std::size_t>(next - initial_.regions.data());
    ++generation_;
    return true;
}

const LevelRegion* World::regionAt(Vec3 feet) const {
    const LevelRegion* next = nullptr;
    for (const auto& region : initial_.regions) {
        for (const auto& bounds : region.bounds) {
            if (std::abs(feet.x - bounds.center.x) > bounds.halfSize.x ||
                std::abs(feet.z - bounds.center.z) > bounds.halfSize.z) continue;
            if (!next || region.transition) next = &region;
            break;
        }
    }
    return next;
}

const LevelRegion* World::region() const {
    return region_ ? &initial_.regions[*region_] : nullptr;
}

std::optional<RegionLook> World::currentLook() const {
    const auto* active = region();
    if (!active) return std::nullopt;
    if (!active->lookTransition) return active->look;
    const auto& seam = *active->lookTransition;
    const auto findLook = [&](const std::string& name) -> const RegionLook& {
        return *std::find_if(initial_.regions.begin(), initial_.regions.end(),
            [&](const LevelRegion& entry) { return entry.name == name; })->look;
    };
    const auto& from = findLook(seam.from);
    const auto& to = findLook(seam.to);
    const auto& bounds = active->bounds.front();
    const float offset = (regionSample_.x - bounds.center.x) * seam.axis.x +
                         (regionSample_.z - bounds.center.z) * seam.axis.z;
    const float radius = bounds.halfSize.x * std::abs(seam.axis.x) + bounds.halfSize.z * std::abs(seam.axis.z);
    const float fraction = std::clamp(0.5f + offset / (2 * radius), 0.0f, 1.0f);
    const float t = fraction * fraction * (3 - 2 * fraction);
    const auto blend = [t](float a, float b) { return a + (b - a) * t; };
    const auto color = [&](Vec3 a, Vec3 b) {
        return Vec3{blend(a.x, b.x), blend(a.y, b.y), blend(a.z, b.z)};
    };
    RegionLook result{color(from.ambient, to.ambient), blend(from.ambientStrength, to.ambientStrength),
        color(from.zenith, to.zenith), color(from.horizon, to.horizon), color(from.ground, to.ground),
        color(from.fog, to.fog), blend(from.fogDensity, to.fogDensity), blend(from.exposure, to.exposure),
        blend(from.saturation, to.saturation), blend(from.bloom, to.bloom), {}};
    result.environment = from.environment;
    result.nextEnvironment = to.environment;
    result.environmentMix = t;
    result.balance = color(from.balance,to.balance);
    result.contrast = blend(from.contrast,to.contrast);
    for (std::size_t i = 0; i < result.palette.size(); ++i) result.palette[i] = color(from.palette[i], to.palette[i]);
    return result;
}

SceneSnapshot World::snapshot() {
    return {++frame_, generation_, boxes_, lights(), initial_.accent, lampBroken_, currentLook()};
}
}

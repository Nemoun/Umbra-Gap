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
    std::optional<std::size_t> next;
    for (std::size_t i = 0; i < initial_.regions.size(); ++i) {
        const auto& region = initial_.regions[i];
        for (const auto& bounds : region.bounds) {
            if (std::abs(feet.x - bounds.center.x) > bounds.halfSize.x ||
                std::abs(feet.z - bounds.center.z) > bounds.halfSize.z) continue;
            if (!next || region.transition) next = i;
            break;
        }
    }
    if (!next || region_ == next) return false;
    region_ = next;
    ++generation_;
    return true;
}

const LevelRegion* World::region() const {
    return region_ ? &initial_.regions[*region_] : nullptr;
}

SceneSnapshot World::snapshot() {
    return {++frame_, generation_, boxes_, lights(), initial_.accent, lampBroken_};
}
}

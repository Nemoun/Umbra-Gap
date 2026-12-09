#include "World.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace umbra {
World::World(LevelDefinition level)
    : initial_(std::move(level)), boxes_(initial_.boxes), lightEnabled_(initial_.light.enabled) {}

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
    lampBroken_ = false;
    lightEnabled_ = initial_.light.enabled;
    ++generation_;
}

void World::reload(LevelDefinition level) {
    SceneBoxes boxes = level.boxes;
    initial_ = std::move(level);
    boxes_ = std::move(boxes);
    lampBroken_ = false;
    lightEnabled_ = initial_.light.enabled;
    ++generation_;
}

void World::toggleLight() {
    if (!lampBroken_) lightEnabled_ = !lightEnabled_;
}

bool World::breakLight(ObjectId target) {
    if (lampBroken_ || initial_.light.source != target) return false;
    lampBroken_ = true;
    lightEnabled_ = false;
    return true;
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

SceneSnapshot World::snapshot() {
    return {++frame_, generation_, boxes_, lights(), initial_.accent, lampBroken_};
}
}

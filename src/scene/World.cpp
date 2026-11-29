#include "World.hpp"

#include <algorithm>
#include <stdexcept>

namespace umbra {
namespace {
constexpr std::array<SceneBox, 4> initialBoxes{{
    {ObjectId::Ground, {{0.0f, -0.15f, -3.0f}, {8.0f, 0.15f, 10.0f}}, 0.47f},
    {ObjectId::Crate, {{-2.2f, 0.55f, -3.0f}, {0.55f, 0.55f, 0.55f}}, 0.80f},
    {ObjectId::LampStand, {{0.0f, 1.75f, -5.5f}, {0.12f, 1.75f, 0.12f}}, 0.52f},
    {ObjectId::LampHead, {{0.0f, 3.5f, -5.2f}, {0.32f, 0.18f, 0.38f}}, 1.0f}
}};
}

World::World() : boxes_(initialBoxes) {}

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
    boxes_ = initialBoxes;
    lightEnabled_ = true;
    ++generation_;
}

void World::toggleLight() {
    lightEnabled_ = !lightEnabled_;
}

SceneSnapshot World::snapshot() {
    const Transform head = transform(ObjectId::LampHead);
    const SceneLight light{ObjectId::LampHead, head.center, {0.0f, -0.8f, 0.6f},
                           0.72f, 0.95f, 16.0f, 2.5f, lightEnabled_};
    return {++frame_, generation_, boxes_, light};
}
}

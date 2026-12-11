#pragma once

#include "LevelLoader.hpp"

#include <cstddef>

namespace umbra {
class World {
public:
    explicit World(LevelDefinition level);
    Transform transform(ObjectId id) const;
    void setTransform(ObjectId id, const Transform& transform);
    void toggleLight();
    bool breakLight(ObjectId target);
    std::optional<Vec3> breakableLampTarget(ObjectId target) const;
    bool lampBroken() const { return lampBroken_; }
    void reset();
    void reload(LevelDefinition level);
    SceneSnapshot snapshot();
    SceneLight light() const;
    SceneLights lights() const;
    const std::vector<SceneLight>& regionalLights() const { return regionalLights_; }
    bool updateRegion(Vec3 feet);
    const LevelRegion* regionAt(Vec3 feet) const;
    const LevelRegion* region() const;
    std::optional<RegionLook> currentLook() const;
    std::uint64_t generation() const { return generation_; }
    const SceneBoxes& boxes() const { return boxes_; }
    const LevelDefinition& definition() const { return initial_; }

private:
    std::size_t boxIndex(ObjectId id) const;

    LevelDefinition initial_;
    SceneBoxes boxes_;
    std::vector<SceneLight> regionalLights_;
    std::uint64_t frame_ = 0;
    std::uint64_t generation_ = 1;
    bool lampBroken_ = false;
    bool lightEnabled_ = true;
    std::optional<std::size_t> region_;
    Vec3 regionSample_;
};
}

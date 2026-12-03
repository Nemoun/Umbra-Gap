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
    void reset();
    void reload(LevelDefinition level);
    SceneSnapshot snapshot();
    SceneLight light() const;
    SceneLights lights() const;
    const SceneBoxes& boxes() const { return boxes_; }
    const LevelDefinition& definition() const { return initial_; }

private:
    std::size_t boxIndex(ObjectId id) const;

    LevelDefinition initial_;
    SceneBoxes boxes_;
    std::uint64_t frame_ = 0;
    std::uint64_t generation_ = 1;
    bool lightEnabled_ = true;
};
}

#pragma once

#include "SceneSnapshot.hpp"

#include <cstddef>

namespace umbra {
class World {
public:
    World();
    Transform transform(ObjectId id) const;
    void setTransform(ObjectId id, const Transform& transform);
    void toggleLight();
    void reset();
    SceneSnapshot snapshot();
    const SceneBoxes& boxes() const { return boxes_; }

private:
    std::size_t boxIndex(ObjectId id) const;

    SceneBoxes boxes_;
    std::uint64_t frame_ = 0;
    std::uint64_t generation_ = 1;
    bool lightEnabled_ = true;
};
}

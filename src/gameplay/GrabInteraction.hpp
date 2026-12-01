#pragma once

#include "../physics/CollisionWorld.hpp"

namespace umbra {
class PlayerController;
class World;

class GrabInteraction {
public:
    std::optional<ObjectId> target(const World& world, const CollisionWorld& collision, Vec3 feet) const;
    void toggle(const World& world, const CollisionWorld& collision, Vec3 feet);
    void move(World& world, const CollisionWorld& collision, PlayerController& player,
              float horizontalIntent, float seconds) const;
    std::optional<ObjectId> held() const { return held_; }

private:
    std::optional<ObjectId> held_;
};
}

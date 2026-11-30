#pragma once

#include "../physics/CollisionWorld.hpp"

namespace umbra {
class PlayerController {
public:
    void step(Vec3 direction, bool sprint, bool crouch, float seconds, const CollisionWorld& collision);
    Capsule capsule() const;
    Vec3 position() const { return position_; }
    float yaw() const { return yaw_; }

private:
    Vec3 position_;
    float yaw_ = 3.1415927f;
    bool crouching_ = false;
};
}

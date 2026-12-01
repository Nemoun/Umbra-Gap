#pragma once

#include "../physics/CollisionWorld.hpp"

namespace umbra {
class PlayerController {
public:
    void spawn(Vec3 position, float yaw) { position_ = position; yaw_ = yaw; crouching_ = false; }
    void step(Vec3 direction, bool sprint, bool crouch, float seconds, const CollisionWorld& collision);
    Capsule capsule() const;
    bool crouching() const { return crouching_; }
    void translateAlongTrack(float dx) { position_.x += dx; }
    Vec3 position() const { return position_; }
    float yaw() const { return yaw_; }

private:
    Vec3 position_;
    float yaw_ = 3.1415927f;
    bool crouching_ = false;
};
}

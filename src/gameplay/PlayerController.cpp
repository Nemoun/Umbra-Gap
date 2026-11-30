#include "PlayerController.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
namespace {
constexpr float radius = 0.35f;
constexpr float standingHeight = 1.40f;
constexpr float crouchingHeight = 0.80f;
}

Capsule PlayerController::capsule() const {
    return {position_, radius, crouching_ ? crouchingHeight : standingHeight};
}

void PlayerController::step(Vec3 direction, bool sprint, bool crouch, float seconds,
                            const CollisionWorld& collision) {
    constexpr float crouchSpeed = 1.5f;
    constexpr float walkSpeed = 3.0f;
    constexpr float sprintSpeed = 5.0f;
    if (crouch || !crouching_ || !collision.overlaps({position_, radius, standingHeight})) {
        crouching_ = crouch;
    }

    const float length = std::hypot(direction.x, direction.z);
    if (length == 0.0f) {
        return;
    }
    const float speed = crouching_ ? crouchSpeed : (sprint ? sprintSpeed : walkSpeed);
    const float stride = speed * seconds / std::max(length, 1.0f);
    position_ = collision.moveCapsule(capsule(), {direction.x * stride, 0.0f, direction.z * stride});
    yaw_ = std::atan2(direction.x, direction.z);
}
}

#include "PlayerController.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
void PlayerController::step(Vec3 direction, bool sprint, bool crouch, float seconds) {
    constexpr float crouchSpeed = 1.5f;
    constexpr float walkSpeed = 3.0f;
    constexpr float sprintSpeed = 5.0f;
    crouching_ = crouch;

    const float length = std::hypot(direction.x, direction.z);
    if (length == 0.0f) {
        return;
    }
    const float speed = crouch ? crouchSpeed : (sprint ? sprintSpeed : walkSpeed);
    const float stride = speed * seconds / std::max(length, 1.0f);
    position_.x += direction.x * stride;
    position_.z += direction.z * stride;
    yaw_ = std::atan2(direction.x, direction.z);
}
}

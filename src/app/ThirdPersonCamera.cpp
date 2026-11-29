#include "ThirdPersonCamera.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
void ThirdPersonCamera::orbit(float deltaX, float deltaY) {
    constexpr float radiansPerPixel = 0.003f;
    constexpr float fullTurn = 6.2831853f;
    yaw_ = std::remainder(yaw_ + deltaX * radiansPerPixel, fullTurn);
    pitch_ = std::clamp(pitch_ + deltaY * radiansPerPixel, 0.08f, 1.22f);
}

Vec3 ThirdPersonCamera::horizontalForward() const {
    return {std::sin(yaw_), 0.0f, -std::cos(yaw_)};
}

CameraView ThirdPersonCamera::view(Vec3 target) const {
    constexpr float distance = 5.5f;
    const Vec3 heading = horizontalForward();
    const float sinPitch = std::sin(pitch_);
    const float cosPitch = std::cos(pitch_);
    const Vec3 forward{heading.x * cosPitch, -sinPitch, heading.z * cosPitch};
    return {
        {target.x - distance * forward.x,
         target.y - distance * forward.y,
         target.z - distance * forward.z},
        {-heading.z, 0.0f, heading.x},
        {heading.x * sinPitch, cosPitch, heading.z * sinPitch},
        forward
    };
}
}

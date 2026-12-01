#include "ThirdPersonCamera.hpp"

#include "../physics/CollisionWorld.hpp"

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

CameraView ThirdPersonCamera::view(Vec3 target, const CollisionWorld& collision, float minimumPitch) const {
    constexpr float distance = 5.5f;
    const Vec3 heading = horizontalForward();
    const float pitch = std::max(pitch_, minimumPitch);
    const float sinPitch = std::sin(pitch);
    const float cosPitch = std::cos(pitch);
    const Vec3 forward{heading.x * cosPitch, -sinPitch, heading.z * cosPitch};
    const Vec3 idealEye{target.x - distance * forward.x, target.y - distance * forward.y,
                        target.z - distance * forward.z};
    const auto hit = collision.castSegment(target, idealEye, CollisionMask::Camera, 0.18f);
    const float followDistance = hit ? std::max(0.0f, distance * hit->fraction - 0.02f) : distance;
    return {
        {target.x - followDistance * forward.x,
         target.y - followDistance * forward.y,
         target.z - followDistance * forward.z},
        {-heading.z, 0.0f, heading.x},
        {heading.x * sinPitch, cosPitch, heading.z * sinPitch},
        forward
    };
}
}

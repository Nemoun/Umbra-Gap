#include "ThirdPersonCamera.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
Vec3 CameraView::project(Vec3 point, float width, float height) const {
    const auto dot = [&](Vec3 axis) {
        return (point.x-eye.x)*axis.x + (point.y-eye.y)*axis.y + (point.z-eye.z)*axis.z;
    };
    const float depth = dot(forward);
    const float factor = .5f*height*lens/std::max(depth,nearPlane);
    return {width*.5f+factor*dot(right), height*.5f-factor*dot(up), depth};
}

void ThirdPersonCamera::orbit(float deltaX, float deltaY) {
    constexpr float radiansPerPixel = 0.003f;
    constexpr float fullTurn = 6.2831853f;
    yaw_ = std::remainder(yaw_ + deltaX * radiansPerPixel, fullTurn);
    pitch_ = std::clamp(pitch_ + deltaY * radiansPerPixel,
                        firstPerson_ ? -1.45f : 0.08f, firstPerson_ ? 1.45f : 1.22f);
}

Vec3 ThirdPersonCamera::horizontalForward() const {
    return {std::sin(yaw_), 0.0f, -std::cos(yaw_)};
}

CameraView ThirdPersonCamera::basis(float pitch) const {
    return CameraView::oriented(yaw_, pitch);
}

CameraView CameraView::oriented(float yaw, float pitch) {
    const Vec3 heading{std::sin(yaw), 0, -std::cos(yaw)};
    const float sinPitch = std::sin(pitch);
    const float cosPitch = std::cos(pitch);
    return {{}, {-heading.z, 0.0f, heading.x},
            {heading.x * sinPitch, cosPitch, heading.z * sinPitch},
            {heading.x * cosPitch, -sinPitch, heading.z * cosPitch}};
}

CameraView ThirdPersonCamera::eyeView(Vec3 eye) const {
    auto result = basis(pitch_);
    result.eye = eye;
    result.hidePlayer = true;
    return result;
}

CameraView ThirdPersonCamera::view(Vec3 target, const CollisionWorld& collision) const {
    constexpr float distance = 5.5f;
    auto result = basis(std::clamp(pitch_, 0.08f, 1.22f));
    const Vec3 forward = result.forward;
    const Vec3 idealEye{target.x - distance * forward.x, target.y - distance * forward.y,
                        target.z - distance * forward.z};
    const auto hit = collision.castSegment(target, idealEye, CollisionMask::Camera, 0.18f);
    const float followDistance = hit ? std::max(0.0f, distance * hit->fraction - 0.02f) : distance;
    result.eye = {target.x - followDistance * forward.x, target.y - followDistance * forward.y,
                  target.z - followDistance * forward.z};
    return result;
}
}

#pragma once

#include "../math/Vec3.hpp"

namespace umbra {
class CollisionWorld;

struct CameraView {
    static constexpr float focal = 1.73f, nearPlane = .10f, farPlane = 100.f;
    Vec3 eye;
    Vec3 right;
    Vec3 up;
    Vec3 forward;
    bool hidePlayer = false;
    float lens = focal;
    static CameraView oriented(float yaw, float pitch);
    // Top-left screen coordinates and signed depth along the view direction.
    Vec3 project(Vec3 point, float width, float height) const;
};

class ThirdPersonCamera {
public:
    void face(float yaw) { yaw_ = yaw; }
    void orbit(float deltaX, float deltaY);
    void togglePerspective() { firstPerson_ = !firstPerson_; }
    bool firstPerson() const { return firstPerson_; }
    Vec3 horizontalForward() const;
    CameraView eyeView(Vec3 eye) const;
    CameraView view(Vec3 target, const CollisionWorld& collision) const;

private:
    CameraView basis(float pitch) const;
    float yaw_ = 0.0f;
    float pitch_ = 0.22f;
    bool firstPerson_ = false;
};
}

#pragma once

#include "../math/Vec3.hpp"

namespace umbra {
class CollisionWorld;

struct CameraView {
    Vec3 eye;
    Vec3 right;
    Vec3 up;
    Vec3 forward;
};

class ThirdPersonCamera {
public:
    void face(float yaw) { yaw_ = yaw; }
    void orbit(float deltaX, float deltaY);
    Vec3 horizontalForward() const;
    CameraView view(Vec3 target, const CollisionWorld& collision, float minimumPitch = 0.0f) const;

private:
    float yaw_ = 0.0f;
    float pitch_ = 0.38f;
};
}

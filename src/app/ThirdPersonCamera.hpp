#pragma once

#include "../math/Vec3.hpp"

namespace umbra {
struct CameraView {
    Vec3 eye;
    Vec3 right;
    Vec3 up;
    Vec3 forward;
};

class ThirdPersonCamera {
public:
    void orbit(float deltaX, float deltaY);
    Vec3 horizontalForward() const;
    CameraView view(Vec3 target) const;

private:
    float yaw_ = 0.0f;
    float pitch_ = 0.38f;
};
}

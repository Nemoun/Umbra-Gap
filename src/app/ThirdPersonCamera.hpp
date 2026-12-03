#pragma once

#include "../math/Vec3.hpp"

namespace umbra {
class CollisionWorld;

struct CameraView {
    Vec3 eye;
    Vec3 right;
    Vec3 up;
    Vec3 forward;
    bool hidePlayer = false;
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
    float pitch_ = 0.38f;
    bool firstPerson_ = false;
};
}

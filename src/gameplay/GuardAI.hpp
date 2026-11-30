#pragma once

#include "../scene/LevelLoader.hpp"

namespace umbra {
class CollisionWorld;

class GuardAI {
public:
    explicit GuardAI(const GuardRoute& route);
    void step(float seconds, const Transform& player, float exposure,
              const CollisionWorld& collision, bool holdPatrol);
    Vec3 position() const { return position_; }
    float yaw() const { return yaw_; }
    float alert() const { return alert_; }
    bool seesPlayer() const { return seesPlayer_; }
    bool detected() const { return detected_; }

private:
    void patrol(float distance);
    GuardRoute route_;
    Vec3 position_;
    std::size_t next_ = 0;
    float yaw_ = 0.0f;
    float alert_ = 0.0f;
    bool seesPlayer_ = false;
    bool detected_ = false;
};
}

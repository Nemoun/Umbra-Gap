#pragma once

#include "NoiseActions.hpp"
#include "../scene/CharacterMotion.hpp"
#include "../scene/LevelLoader.hpp"

namespace umbra {
class CollisionWorld;
enum class GuardActivity { Patrol, Investigate, Search, Return };

class GuardAI {
public:
    static constexpr float visionHalfAngle = 0.872664626f;
    static float visionRange(float exposure);
    Vec3 eye() const { return {position_.x, position_.y + 1.55f, position_.z}; }
    explicit GuardAI(const GuardRoute& route);
    void step(float seconds, const Transform& player, float exposure,
              const CollisionWorld& collision, bool holdPatrol, const StepSounds& sounds = {});
    Vec3 position() const { return position_; }
    float yaw() const { return yaw_; }
    std::optional<SceneLight> flashlight(CharacterPose pose = {}) const;
    std::optional<Vec3> stepStyled(CharacterMotion& motion, float seconds, const Transform& player,
                                   float exposure, const CollisionWorld& collision, bool hold, const StepSounds& sounds);
    float alert() const { return alert_; }
    std::uint32_t id() const { return route_.id; }
    bool seesPlayer() const { return seesPlayer_; }
    bool investigatingDecoy() const { return investigatingDecoy_ && activity_ == GuardActivity::Investigate; }
    bool detected() const { return detected_; }
    GuardActivity activity() const { return activity_; }
    void advancePatrol(float seconds);

private:
    void patrol(float distance);
    void moveForActivity(float seconds, const CollisionWorld& collision);
    void hear(const StepSounds& sounds, const CollisionWorld& collision);
    bool walkTo(Vec3 goal, float distance, float arrival, const CollisionWorld& collision);
    void startReturn(const CollisionWorld& collision);
    GuardRoute route_;
    Vec3 position_;
    std::size_t next_ = 0;
    float yaw_ = 0.0f;
    float alert_ = 0.0f;
    bool seesPlayer_ = false;
    bool detected_ = false;
    GuardActivity activity_ = GuardActivity::Patrol;
    Vec3 soundTarget_;
    Vec3 patrolOrigin_;
    bool investigatingDecoy_ = false;
    float hesitation_ = 0;
    float activityTime_ = 0.0f;
};
}

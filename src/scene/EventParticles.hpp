#pragma once

#include "SceneSnapshot.hpp"

namespace umbra {
class CollisionWorld;

enum class ParticleKind { Glass, Spark, Dust, Ring, Flash };

struct EventParticle {
    ParticleKind kind;
    Transform body;
    Vec3 velocity;
    float pitch;
    float life;
    float duration;
};

struct DragPuff {
    Vec3 position;
    float age;
};

class EventParticles {
public:
    void shatter(Vec3 position);
    void drag(const Transform& box, float dx);
    const std::vector<DragPuff>& puffs() const { return puffs_; }
    void startle(ObjectId fixture) { startled_ = fixture; flightAge_ = 0; }
    float flightAge() const { return flightAge_; }
    std::optional<ObjectId> startled() const { return startled_; }
    void impact(Vec3 position);
    void footstep(Vec3 position);
    void step(float seconds, const CollisionWorld& collision);
    const std::vector<EventParticle>& active() const { return particles_; }

private:
    void emit(ParticleKind kind, Vec3 position, Vec3 size, Vec3 velocity, float life);
    float random();

    std::optional<ObjectId> startled_;
    float flightAge_ = 0;
    float dragged_ = 0;
    std::vector<DragPuff> puffs_;
    std::vector<EventParticle> particles_;
    std::uint32_t seed_ = 0xbe8729a1u;
};
}

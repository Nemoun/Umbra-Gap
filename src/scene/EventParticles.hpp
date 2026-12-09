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

class EventParticles {
public:
    void shatter(Vec3 position);
    void impact(Vec3 position);
    void footstep(Vec3 position);
    void step(float seconds, const CollisionWorld& collision);
    const std::vector<EventParticle>& active() const { return particles_; }

private:
    void emit(ParticleKind kind, Vec3 position, Vec3 size, Vec3 velocity, float life);
    float random();

    std::vector<EventParticle> particles_;
    std::uint32_t seed_ = 0xbe8729a1u;
};
}

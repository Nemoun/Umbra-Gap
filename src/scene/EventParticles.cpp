#include "EventParticles.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
float EventParticles::random() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return static_cast<float>(seed_ >> 8) / 16777216.0f;
}

void EventParticles::emit(ParticleKind kind, Vec3 position, Vec3 size, Vec3 velocity, float life) {
    constexpr std::size_t capacity = 128;
    if (particles_.size() == capacity) particles_.erase(particles_.begin());
    particles_.push_back({kind, {position, size, random() * 6.2831853f}, velocity,
                          random() * 3.1415927f, life, life});
}

void EventParticles::shatter(Vec3 position) {
    emit(ParticleKind::Flash, position, {0.14f,0.14f,0.14f}, {}, 0.14f);
    for (int i = 0; i < 30; ++i) {
        const float angle = i * 2.399963f;
        const float speed = 0.6f + 2.6f * random();
        const bool glass = i < 15;
        const float size = glass ? 0.024f + 0.040f * random() : 0.013f + 0.014f * random();
        emit(glass ? ParticleKind::Glass : ParticleKind::Spark, position,
             {size, 0.065f + size, size},
             {speed * std::cos(angle), -1.0f + 2.7f * random(), speed * std::sin(angle)},
             glass ? 1.5f + 0.9f * random() : 0.36f + 0.48f * random());
    }
}

void EventParticles::impact(Vec3 position) {
    position.y += 0.035f;
    emit(ParticleKind::Ring, position, {0.14f,0.015f,0.14f}, {}, 0.39f);
    footstep(position);
}

void EventParticles::footstep(Vec3 position) {
    position.y += 0.025f;
    for (int i = 0; i < 4; ++i) {
        const float angle = random() * 6.2831853f;
        const float size = 0.018f + 0.028f * random();
        emit(ParticleKind::Dust, position, {size,size*0.65f,size},
             {0.45f * std::cos(angle), 0.10f + 0.25f * random(), 0.45f * std::sin(angle)},
             0.24f + 0.33f * random());
    }
}

void EventParticles::drag(const Transform& box, float dx) {
    dragged_ += std::abs(dx);
    if (dragged_ < .16f) return;
    dragged_ -= .16f;
    const auto& p = box.center;
    const auto& h = box.halfSize;
    const float tail = p.x-std::copysign(h.x,dx);
    for (float side : {-1.f,1.f})
        puffs_.push_back({{tail,p.y-h.y+.034f,p.z+side*h.z},0});
}

void EventParticles::step(float seconds, const CollisionWorld& collision) {
    if (startled_ && (flightAge_ += seconds) >= 1.2f) startled_.reset();
    for (auto& puff : puffs_) puff.age += seconds;
    puffs_.erase(std::remove_if(puffs_.begin(),puffs_.end(),
        [](const DragPuff& puff) { return puff.age >= .52f; }),puffs_.end());
    for (auto& p : particles_) {
        p.life -= seconds;
        if (p.life <= 0.0f) continue;
        if (p.kind == ParticleKind::Ring) {
            p.body.halfSize.x += 2.2f * seconds;
            p.body.halfSize.z = p.body.halfSize.x;
        } else if (p.kind == ParticleKind::Glass || p.kind == ParticleKind::Spark) {
            // A settled shard stays visible briefly before its remaining life expires.
            if (p.velocity.x == 0 && p.velocity.y == 0 && p.velocity.z == 0) continue;
            const auto start = p.body.center;
            p.velocity.y -= (p.kind == ParticleKind::Glass ? 8.1f : 5.0f) * seconds;
            const Vec3 end{start.x + p.velocity.x * seconds, start.y + p.velocity.y * seconds,
                           start.z + p.velocity.z * seconds};
            if (const auto hit = collision.castSegment(start, end, CollisionMask::Solid, 0.0f, ObjectId::LampHead)) {
                const float t = std::max(0.0f, hit->fraction - 0.05f);
                p.body.center = {start.x + (end.x - start.x)*t, start.y + (end.y - start.y)*t,
                                 start.z + (end.z - start.z)*t};
                p.velocity = {};
                p.pitch = 1.5707963f;
            } else {
                p.body.center = end;
                p.body.yaw += 5.0f * seconds;
                p.pitch += 9.0f * seconds;
            }
        } else if (p.kind == ParticleKind::Dust) {
            p.body.center.x += p.velocity.x * seconds;
            p.body.center.y += p.velocity.y * seconds;
            p.body.center.z += p.velocity.z * seconds;
            p.body.halfSize.x += 0.05f * seconds;
            p.body.halfSize.z = p.body.halfSize.x;
        }
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
        [](const EventParticle& p) { return p.life <= 0.0f; }), particles_.end());
}
}

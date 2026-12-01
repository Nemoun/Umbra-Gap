#include "GrabInteraction.hpp"

#include "PlayerController.hpp"
#include "../scene/World.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
void GrabInteraction::toggle(const World& world, const CollisionWorld& collision, Vec3 feet) {
    if (held_) {
        held_.reset();
        return;
    }
    held_ = target(world, collision, feet);
}

std::optional<ObjectId> GrabInteraction::target(const World& world, const CollisionWorld& collision, Vec3 feet) const {
    const Vec3 hand{feet.x, feet.y + 0.60f, feet.z};
    float nearest = 1.50f;
    std::optional<ObjectId> result;
    for (const ObjectId id : {ObjectId::Crate, ObjectId::LampStand}) {
        Vec3 target = world.transform(id).center;
        target.y = hand.y;
        const float distance = std::hypot(target.x - hand.x, target.z - hand.z);
        if (distance > nearest) {
            continue;
        }
        const auto hit = collision.castSegment(hand, target, CollisionMask::Solid);
        if (hit && hit->object == id) {
            result = id;
            nearest = distance;
        }
    }
    return result;
}

void GrabInteraction::move(World& world, const CollisionWorld& collision, PlayerController& player,
                           float horizontalIntent, float seconds) const {
    if (!held_ || std::abs(horizontalIntent) < 1e-5f) {
        return;
    }

    const ObjectId id = *held_;
    const bool lamp = id == ObjectId::LampStand;
    const auto linked = lamp ? std::optional<ObjectId>{ObjectId::LampHead} : std::nullopt;
    Transform body = world.transform(id);
    constexpr float trackSpeed = 1.8f;
    const float targetX = std::clamp(body.center.x + horizontalIntent * trackSpeed * seconds,
                                    lamp ? -3.2f : -3.5f, lamp ? 0.0f : 3.5f);
    float dx = collision.limitBoxTrack(id, targetX - body.center.x, linked);
    if (linked) {
        dx = collision.limitBoxTrack(*linked, dx, id);
    }
    dx = collision.limitCapsuleTrack(player.capsule(), dx);
    body.center.x += dx;
    world.setTransform(id, body);
    if (linked) {
        Transform head = world.transform(*linked);
        head.center.x += dx;
        world.setTransform(*linked, head);
    }
    player.translateAlongTrack(dx);
}
}

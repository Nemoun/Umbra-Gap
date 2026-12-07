#include "CharacterMotion.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
namespace {
Vec3 rotatePitch(Vec3 value, float angle) {
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    return {value.x, c * value.y - s * value.z, s * value.y + c * value.z};
}

Vec3 add(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
}

void CharacterMotion::step(float distance, bool crouched, float seconds) {
    const float speed = distance / seconds;
    const float targetStride = std::min(speed / 2.1f, 1.0f);
    const float transition = std::min(seconds * 7.0f, 1.0f);
    pose_.stride += (targetStride - pose_.stride) * transition;
    pose_.crouch += ((crouched ? 1.0f : 0.0f) - pose_.crouch) * transition;
    cycle_ = std::fmod(cycle_ + distance / (0.85f - 0.28f * pose_.crouch), 1.0f);

    constexpr float frames[] = {0.0f, 1.0f, 0.0f, -1.0f, 0.0f};
    const float index = cycle_ * 4.0f;
    const auto frame = static_cast<std::size_t>(index);
    const float fraction = index - static_cast<float>(frame);
    const float weight = fraction * fraction * (3.0f - 2.0f * fraction);
    pose_.gait = frames[frame] + (frames[frame + 1] - frames[frame]) * weight;
}

std::array<CharacterPart, 21> characterParts(Vec3 feet, float yaw, float height, CharacterPose pose, bool guard, Vec3* rightHand) {
    std::array<CharacterPart, 21> parts{};
    std::size_t count = 0;
    const float sine = std::sin(yaw);
    const float cosine = std::cos(yaw);
    const auto toWorld = [&](Vec3 p) {
        return Vec3{feet.x + height * (p.x * cosine + p.z * sine), feet.y + height * p.y,
                    feet.z + height * (-p.x * sine + p.z * cosine)};
    };
    const auto addPart = [&](Vec3 center, Vec3 halfSize, float pitch, MaterialKind material,
                             MeshKind mesh = MeshKind::Bevel) {
        parts[count++] = {{toWorld(center), {height * halfSize.x, height * halfSize.y, height * halfSize.z}, yaw},
                          pitch, material, mesh};
    };
    const auto jacket = guard ? MaterialKind::Uniform : MaterialKind::Charcoal;
    const float crouch = pose.crouch;
    const float swing = pose.gait * pose.stride * (guard ? 0.78f : 1.0f);
    const Vec3 hip{0.0f, 0.47f - 0.22f * crouch + 0.015f * std::abs(swing), 0.0f};
    const float lean = 0.55f * crouch;
    const float torsoHeight = 1.0f - 0.18f * crouch;
    const auto torso = [&](float x, float y, float z) {
        return add(hip, rotatePitch({x, y * torsoHeight, z}, lean));
    };

    addPart(torso(0, 0.16f, 0), {guard ? 0.160f : 0.143f, 0.154f * torsoHeight, 0.090f}, lean, jacket, MeshKind::Jacket);
    addPart(torso(0, 0.032f, 0), {0.139f, 0.025f, 0.083f}, lean, MaterialKind::Steel);
    addPart(torso(0, 0.16f, -0.085f), {0.102f, guard ? 0.073f : 0.115f, 0.065f}, lean,
            guard ? MaterialKind::Charcoal : MaterialKind::Leather);
    addPart(torso(0, 0.365f, 0.013f), {0.089f, 0.094f, 0.083f}, -0.14f * crouch, MaterialKind::Leather, MeshKind::Hood);
    addPart(torso(0, 0.426f, 0.008f), {guard ? 0.143f : 0.098f, guard ? 0.055f : 0.080f, guard ? 0.135f : 0.094f},
            -0.14f * crouch, jacket, guard ? MeshKind::Cap : MeshKind::Hood);

    for (float side : {-1.0f, 1.0f}) {
        const float thighPitch = 0.63f * swing * side + -0.86f * crouch;
        const float shinPitch = thighPitch + 1.36f * crouch - 0.32f * std::max(0.0f, -swing * side);
        const float leg = 0.203f * (1.0f - 0.36f * crouch);
        const Vec3 socket = add(hip, {0.078f * side, 0.0f, 0.012f * side});
        const Vec3 knee = add(socket, rotatePitch({0.0f, -leg, 0.0f}, thighPitch));
        const Vec3 ankle = add(knee, rotatePitch({0.0f, -leg, 0.0f}, shinPitch));
        addPart(add(socket, rotatePitch({0, -leg / 2, 0}, thighPitch)), {0.058f, leg / 2, 0.057f},
                thighPitch, MaterialKind::Charcoal, MeshKind::Sleeve);
        addPart(add(knee, rotatePitch({0, -leg / 2, 0}, shinPitch)), {0.049f, leg / 2, 0.048f},
                shinPitch, jacket, MeshKind::Sleeve);
        addPart(add(ankle, {0, -0.025f, 0.025f}), {0.055f, 0.039f, 0.085f},
                0.0f, MaterialKind::Leather);

        const float armPitch = guard && side > 0 ? -0.54f : -swing * side * 0.52f - 0.39f * crouch;
        const Vec3 shoulder = torso(side * (guard ? 0.155f : 0.139f), 0.268f, 0);
        const Vec3 elbow = add(shoulder, rotatePitch({0, -0.141f, 0}, armPitch));
        const float forearmPitch = armPitch - (guard && side > 0 ? 0.73f : 0.19f) - 0.57f * crouch;
        if (rightHand && side > 0)
            *rightHand = toWorld(add(elbow, rotatePitch({0,-0.143f,0}, forearmPitch)));
        addPart(add(shoulder, rotatePitch({0, -0.072f, 0}, armPitch)), {0.048f, 0.083f, 0.053f},
                armPitch, jacket, MeshKind::Sleeve);
        addPart(add(elbow, rotatePitch({0, -0.067f, 0}, forearmPitch)), {0.041f, 0.078f, 0.043f},
                forearmPitch, MaterialKind::Charcoal, MeshKind::Sleeve);
    }
    for (float side : {-1.0f, 1.0f}) {
        addPart(torso(side * 0.073f, 0.17f, guard ? 0.082f : -0.15f),
                {0.014f, 0.10f, 0.012f}, lean, MaterialKind::Leather);
    }
    addPart(torso(0, 0.195f, -0.151f), {0.093f, 0.03f, 0.013f}, lean, MaterialKind::Leather);
    addPart(torso(guard ? 0.088f : 0.0f, guard ? 0.236f : 0.17f, guard ? 0.087f : -0.168f),
            {0.019f, 0.023f, 0.008f}, lean, MaterialKind::Brass);
    const auto collar = guard ? MaterialKind::Uniform : MaterialKind::Scarf;
    addPart(torso(0, 0.302f, 0), {0.108f, 0.034f, 0.098f}, lean, collar, MeshKind::Hood);
    addPart(torso(-0.10f, 0.235f, guard ? -0.095f : -0.121f), {0.03f, guard ? 0.073f : 0.096f, 0.018f},
            lean + 0.17f * swing, collar, MeshKind::Sleeve);
    return parts;
}
}

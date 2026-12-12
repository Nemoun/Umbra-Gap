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

namespace {
constexpr float tau = 6.2831853f;
float smooth(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t*t*(3-2*t);
}
Vec3 scale(Vec3 v, float k) { return {v.x*k,v.y*k,v.z*k}; }
Vec3 mix(Vec3 a, Vec3 b, float t) { return add(scale(a,1-t),scale(b,t)); }
Vec3 turn(Vec3 v, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {c*v.x+s*v.z,v.y,c*v.z-s*v.x};
}
float angleTo(float a, float b) { return std::remainder(b-a,tau); }
float keys(float t, std::array<float,5> values) {
    float u = 4*std::clamp(t,0.f,1.f);
    int i = std::min(3,int(u));
    return values[i]+(values[i+1]-values[i])*smooth(u-i);
}
}

void CharacterMotion::trigger(Gesture gesture, Vec3 direction, Vec3 pickup) {
    pose_.pickup = pickup;
    pose_.progress = 0;
    pose_.gesture = gesture;
    eventYaw_ = std::atan2(direction.x,direction.z);
    eventTime_ = 0;
}

std::optional<Vec3> CharacterMotion::animate(const MotionInput& in, float dt) {
    auto& p = pose_;
    if (dt <= 0 || (p.gesture==Gesture::Shock && eventTime_>=.64f)) return {};
    p.styled = true;
    p.time += dt;
    const float distance = std::hypot(in.delta.x,in.delta.z);
    const float speed = distance/dt;
    auto follow = [dt](float& v, float target, float rate) {
        v += (target-v)*(1-std::exp(-rate*dt));
    };
    follow(p.stride,std::min(speed/.85f,1.f),17);
    follow(p.run,smooth((speed-3)/2),10);
    follow(p.crouch,in.crouch ? 1.f : 0.f,12);
    follow(p.sneak,in.sneak && !in.crouch && speed>.01f && speed<=3.05f ? 1.f : 0.f,10);
    follow(p.grip,in.box ? 1.f : 0.f,19);
    p.alert = in.alert;
    p.lamp = in.lamp;
    p.searching = in.searching;
    follow(p.raise,smooth((in.alert-.16f)/.48f),10);
    p.scan = in.lamp ? .115f*std::sin(2.25f*p.time)*(1-p.raise) : 0;
    float facing = in.yaw;
    if (in.box) {
        // Project both palms onto the nearest face, including off-centre grabs.
        const Vec3 h = in.box->halfSize;
        Vec3 v = turn(add(in.feet,scale(in.box->center,-1)),-in.box->yaw);
        const bool end = std::abs(v.x)-h.x > std::abs(v.z)-h.z;
        const float sign = std::copysign(1.f,end ? v.x : v.z);
        facing = in.box->yaw + (end ? -sign*tau/4 : sign>0 ? tau/2 : 0);
        for (int i=0;i<2;++i) {
            const float lateral = (i ? 1.f : -1.f)*sign;
            const float span = end ? h.z : h.x;
            const float spacing = std::min(.19f,.55f*span);
            const float center = std::clamp(end ? v.z : v.x,spacing-span,span-spacing);
            const float offset = spacing*lateral;
            Vec3 point = end ? Vec3{sign*(h.x+.038f),0,center+offset}
                             : Vec3{center-offset,0,sign*(h.z+.038f)};
            point = add(in.box->center,turn(point,in.box->yaw));
            point.y = std::min(in.feet.y+.81f,in.box->center.y+h.y-.05f);
            p.hands[i] = add(point,scale(in.feet,-1));
        }
    }
    const bool shock = p.gesture==Gesture::Shock;
    if (p.gesture!=Gesture::None) {
        eventTime_ += dt;
        float u = eventTime_/(shock ? .64f : p.gesture==Gesture::Collect ? .63f : .45f);
        p.progress = std::min(1.f,u);
        p.reach = shock ? keys(u,{0,1,.73f,.45f,.26f}) : keys(u,{0,.68f,1,.62f,0});
        facing += angleTo(facing,eventYaw_)*(shock ? smooth(u*2.6f) : p.reach);
        if (u>=1 && !shock) p.gesture = Gesture::None;
    }
    if (!initialized_) p.body = p.head = facing;
    float turnError = angleTo(p.body,facing);
    p.body += turnError*(1-std::exp(-9*dt));
    const float idle = 1-p.stride;
    const float glance = in.searching ? .52f*std::sin(4*p.time) :
        p.scan+idle*.25f*std::sin(2*p.time)*smooth(std::sin(.94f*p.time));
    p.head += angleTo(p.head,facing+glance)*(1-std::exp(-21*dt));
    p.head = p.body+std::clamp(angleTo(p.body,p.head),-.84f,.84f);
    if (shock) p.head += .09f*std::sin(eventTime_*52)*std::max(0.f,1-eventTime_*2);

    // Full cycle length in metres. Stance subtracts the actual world displacement
    // so the supporting boot remains planted even during a turn or a lateral pull.
    const float length = in.guard ? 1.13f : 1.36f+.54f*p.run-.46f*p.crouch-.32f*p.sneak-.24f*p.grip;
    if (!in.guard && lastSpeed_<.01f && speed>.01f) cycle_ = .25f;
    const float old = cycle_;
    cycle_ = std::fmod(cycle_+distance/length,1.f);
    p.gait = keys(cycle_,{1,0,-1,0,1});
    p.bob = (.012f+.021f*p.run-.007f*p.sneak)*p.stride*std::sin(cycle_*2*tau)
          + .006f*idle*std::sin(p.time*3);
    const float height = in.guard ? 1.72f : 1.4f;
    std::optional<Vec3> landing;
    for (int i=0;i<2;i++) {
        const float phase = std::fmod(cycle_+.5f*i,1.f);
        const bool hit = phase < std::fmod(old+.5f*i,1.f);
        Vec3 rest = turn({(i ? .082f : -.082f)*height,0,0},p.body);
        auto& foot = p.feetOffset[i];
        if (!initialized_) foot = rest;
        if (speed<.01f) {
            foot = mix(foot,rest,1-std::exp(-14*dt));
        } else if (phase>=.5f || hit) {
            const float t = (phase-.5f)*2;
            const Vec3 direction = scale(in.delta,1/distance);
            const float travel = hit ? .25f-phase : .5f*smooth(t)-.25f;
            Vec3 target = add(rest,scale(direction,travel*length));
            target.y = hit ? 0 : keys(t,{0,.7f,1,.48f,0})*(.125f+.10f*p.run-.065f*p.sneak-.05f*p.crouch);
            foot = mix(foot,target,hit ? 1.f : std::min(1.f,.26f+smooth(t)));
            if (hit) landing = add(in.feet,foot);
        } else {
            foot = add(foot,scale(in.delta,-1));
        }
    }
    auto spring = [dt](float& x,float& v,float target,float stiffness,float drag) {
        v += dt*(stiffness*(target-x)-drag*v);
        x += dt*v;
    };
    recoilSpeed_ += (lastSpeed_-speed)*.48f;
    lastSpeed_ = speed;
    spring(p.recoil,recoilSpeed_,0,155,13);
    spring(p.sway,swaySpeed_,speed*.145f+.24f*p.gait*p.stride+.18f*turnError-p.recoil,95,10);
    spring(p.strap,strapSpeed_,p.sway*.45f+p.bob*6,170,14);
    initialized_ = true;
    return landing;
}

// Work in body-local units (one unit = standing height). Both visible and shadow
// passes consume the same list. Positions of planted feet and palms are world offsets.
std::vector<CharacterPart> styledParts(Vec3 feet, float yaw, float height, CharacterPose p, bool guard) {
    using M = MaterialKind;
    using K = MeshKind;
    std::vector<CharacterPart> parts;
    parts.reserve(40);
    const float body = p.styled ? p.body : yaw;
    const float head = p.styled ? p.head-body : 0;
    auto local = [&](Vec3 offset){ return scale(turn(offset,-body),1/height); };
    auto part = [&](Vec3 pos, Vec3 size, M mat, Vec3 tint, K mesh=K::Hood,
                    float pitch=0, float angle=0, Vec3 glow=Vec3{}) {
        parts.push_back({{add(feet,scale(turn(pos,body),height)),scale(size,height),body+angle},
                         pitch,mat,mesh,tint,glow});
    };
    auto link = [&](Vec3 a,Vec3 b,float r,Vec3 color) {
        Vec3 d = add(b,scale(a,-1));
        float horizontal = std::hypot(d.x,d.z);
        part(mix(a,b,.5f),{r,.5f*std::hypot(horizontal,d.y)+r*.55f,r},M::Uniform,color,
             K::Sleeve,std::atan2(-horizontal,-d.y),std::atan2(d.x,d.z));
    };
    const Vec3 ink{.19f,.14f,.31f}, leather{.55f,.32f,.32f}, trim{2.3f,1.36f,.48f};
    const Vec3 coat = guard ? Vec3{1.03f,.47f,1.25f} : Vec3{1.35f,1.95f,1.65f};
    const Vec3 scarf{4.2f,.61f,.19f};
    const float c = p.crouch, run = p.run, quiet = p.sneak;
    const float shock = p.gesture==Gesture::Shock ? p.reach : 0;
    const float grab = p.grip;
    const float collect = p.gesture==Gesture::Collect ? p.reach : 0;
    const float lean = .04f+.70f*c+.22f*run+.21f*quiet+.22f*grab+.32f*collect+p.recoil-.24f*shock;
    const Vec3 hip{.018f*p.gait*p.stride,.41f-.207f*c-.043f*quiet+p.bob, -.045f*c};
    auto torso = [&](float x,float y,float z) {
        return add(hip,rotatePitch({x,y*(1-.27f*c),z},lean));
    };
    part(torso(0,.155f,0),{guard?.183f:.157f,.18f*(1-.24f*c),.116f},M::Uniform,coat,K::Jacket,lean);
    part(torso(0,.007f,0),{guard?.177f:.158f,.042f,.12f},M::Uniform,ink,K::Hood,lean);
    part(torso(0,.026f,.112f),{.038f,.025f,.014f},M::Brass,trim,K::Bevel,lean);
    const Vec3 skull = torso(0,.412f,.018f);
    auto face = [&](float x,float y,float z){ return add(skull,turn({x,y,z},head)); };
    part(skull,{.158f,.16f,.15f},M::Uniform,guard?leather:coat,K::Hood,0,head);
    part(face(0,.004f,.108f),{.144f,.092f,.062f},M::Uniform,ink,K::Hood,0,head);
    const Vec3 signal = p.alert>=.60f ? Vec3{1.85f,.018f,.008f} :
        p.alert>.01f || p.searching ? Vec3{1.35f,.48f,.035f} : Vec3{.08f,.65f,.78f};
    const float blink = smooth((std::sin(p.time*1.91f)-.988f)/.012f);
    for (float side : {-1.f,1.f}) {
        part(face(side*.056f,.012f,.157f),{.049f,.052f,.024f},M::Brass,guard?ink:trim,K::Hood,0,head);
        part(face(side*.056f,.012f,.18f),{.025f,(.033f+.012f*shock)*(1-.65f*blink),.015f},
             M::Uniform,ink,K::Hood,0,head,guard ? scale(signal,.55f) : Vec3{.8f,.77f,.43f});
    }
    if (guard) {
        part(face(0,.111f,.01f),{.197f,.079f,.184f},M::Uniform,coat,K::Cap,0,head);
        part(face(0,.139f,.168f),{.029f,.026f,.018f},M::Brass,trim,K::Hood,0,head,signal);
        part(torso(0,.245f,-.105f),{.13f,.022f,.016f},M::Uniform,trim,K::Bevel,lean);
    } else {
        part(torso(0,.149f,-.127f),{.124f,.134f,.074f},M::Uniform,leather,K::Hood,lean);
        part(torso(0,.196f,-.175f),{.122f,.066f,.036f},M::Uniform,{1.55f,.80f,.41f},K::Hood,lean);
        part(torso(0,.163f,-.21f),{.028f,.03f,.014f},M::Brass,trim,K::Bevel,lean);
        for (float side : {-1.f,1.f}) {
            link(torso(side*.091f,.30f,.06f),torso(side*.088f,.083f,.078f),.019f,leather);
            link(torso(side*.091f,.14f,-.186f),torso(side*.093f,.018f,-.159f-.069f*p.strap),.015f,trim);
        }
        part(torso(0,.308f,0),{.164f,.064f,.154f},M::Uniform,scarf,K::Hood,lean);
        Vec3 knot = torso(-.134f,.295f,-.095f);
        Vec3 mid = add(knot,rotatePitch({-.027f,-.132f,0},.42f+p.sway+lean));
        Vec3 tip = add(mid,rotatePitch({.022f,-.128f,0},.22f+p.sway+p.strap+lean));
        part(mix(knot,mid,.5f),{.051f,.085f,.023f},M::Uniform,scarf,K::Bevel,.42f+p.sway+lean);
        part(mix(mid,tip,.5f),{.046f,.074f,.021f},M::Uniform,scarf,K::Bevel,.22f+p.sway+p.strap+lean);
    }
    for (int i=0;i<2;++i) {
        float side = i ? 1.f : -1.f;
        Vec3 ankle = p.styled ? local(p.feetOffset[i]) : Vec3{side*.082f,0,0};
        ankle.y += .065f;
        Vec3 socket = add(hip,{side*.08f,0,0});
        Vec3 knee = add(mix(socket,ankle,.49f),{side*.012f,0,.042f+.092f*c+.38f*(ankle.y-.065f)});
        link(socket,knee,.073f,ink);
        link(knee,ankle,.06f,ink);
        part(add(ankle,{0,-.009f,.028f}),{.078f,.056f,.115f},M::Uniform,leather);
        part(add(ankle,{0,-.047f,.032f}),{.08f,.018f,.118f},M::Uniform,ink);
        const Vec3 shoulder = torso(side*(guard?.184f:.151f),.256f,0);
        if (guard) part(shoulder,{.078f,.05f,.112f},M::Uniform,trim,K::Hood,lean);
        float swing = side*p.gait*p.stride;
        float arm = swing*(.54f+.37f*run-.26f*quiet)-.45f*c-.21f*quiet;
        float elbowAngle = arm-.38f-.67f*run-.48f*c-.45f*quiet;
        const float use = i && p.gesture==Gesture::Press ? p.reach : 0;
        const float toss = i && p.gesture==Gesture::Throw ? p.reach : 0;
        arm -= 1.23f*use+.83f*collect+1.53f*toss+1.08f*shock;
        elbowAngle -= 1.03f*use+.96f*collect+1.29f*toss+1.38f*shock;
        Vec3 elbow = add(shoulder,rotatePitch({side*.033f,-.142f,0},arm));
        Vec3 hand = add(elbow,rotatePitch({-side*.018f,-.143f,0},elbowAngle));
        if (guard && i && p.lamp) {
            // Keep the M23 grip exact even while the chest turns towards the light.
            Vec3 anchor;
            characterParts(feet,yaw,height,p,true,&anchor);
            hand = local(add(anchor,scale(feet,-1)));
            elbow = add(mix(shoulder,hand,.49f),{.04f,-.08f+.078f*p.raise,-.07f});
        } else if (grab>.0001f) {
            hand = mix(hand,local(p.hands[i]),grab);
            elbow = mix(elbow,add(mix(shoulder,hand,.52f),{side*.043f,-.062f,0}),grab);
        }
        link(shoulder,elbow,.073f,coat);
        link(elbow,hand,.061f,coat);
        part(hand,{.066f,.069f,.063f},M::Uniform,leather);
    }
    return parts;
}
}

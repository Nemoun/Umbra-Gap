#include "CameraSequence.hpp"

#include "../physics/CollisionWorld.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
namespace {
Vec3 retreat(const CameraView& view, float distance) {
    return {view.eye.x-distance*view.forward.x, view.eye.y-distance*view.forward.y,
            view.eye.z-distance*view.forward.z};
}
}

void CameraSequence::startOpening() {
    *this = {};
    duration_ = 6.4;
}

void CameraSequence::startDeparture(const CameraView& start, const CollisionWorld& collision) {
    departing_ = true;
    time_ = 0;
    duration_ = 1.6;
    retreat_ = start.hidePlayer ? 0.f : 1.2f;
    if (retreat_ > 0) {
        const auto hit = collision.castSegment(start.eye,retreat(start,retreat_),CollisionMask::Camera,.18f);
        if (hit) retreat_ = std::max(0.f,retreat_*hit->fraction-.02f);
    }
}

void CameraSequence::advance(double seconds, bool skip) {
    const double step = std::min(duration_-time_,std::clamp(seconds,0.,.1));
    ambient_ += step;
    time_ += step;
    if (skip || duration_-time_ < 1e-9) time_ = duration_;
}

CameraView CameraSequence::view(const CameraView& gameplay) const {
    if (departing_) {
        // Hold the last pose behind the results, even when the shot was skipped.
        const float p = progress(), t = p*p*(3-2*p);
        auto camera = gameplay;
        camera.eye = retreat(gameplay,retreat_*t);
        camera.lens *= 1-.12f*t;
        return camera;
    }
    if (!active()) return gameplay;

    // Courtyard lamp, fountain, patrol lane, then the collision-resolved spawn view.
    struct Key { float x, y, z, yaw, pitch, lens; };
    const Key keys[] = {
        {-28.35f,2.04f,-5.42f,.85f,.04f,2.18f},
        {-27.5f,2.15f,-4.38f,1.61f,.15f,1.95f},
        {-26.85f,1.85f,-3.72f,2.27f,.25f,1.86f},
        {-28.6f,2.35f,-3.85f,1.61f,.13f,2.02f},
        {-30.8f,2.32f,-4.34f,1.57f,.14f,1.88f},
        {gameplay.eye.x,gameplay.eye.y,gameplay.eye.z,
         std::atan2(gameplay.forward.x,-gameplay.forward.z),std::asin(-gameplay.forward.y),gameplay.lens}
    };
    // Cubic Hermite interpolation with zero velocity at both ends.
    constexpr int last = 5;
    const float u = progress()*last;
    const int i = std::min(int(u),last-1);
    const float t = u-i;
    const auto sample = [&](float Key::*field) {
        const float a = keys[i].*field, b = keys[i+1].*field;
        const float m = i ? .5f*(b-keys[i-1].*field) : 0;
        const float n = i+1 < last ? .5f*(keys[i+2].*field-a) : 0;
        return a+(b-a)*t*t*(3-2*t)+t*(1-t)*((1-t)*m-t*n);
    };
    auto camera = CameraView::oriented(sample(&Key::yaw),sample(&Key::pitch));
    camera.eye = {sample(&Key::x),sample(&Key::y),sample(&Key::z)};
    camera.lens = sample(&Key::lens);
    camera.hidePlayer = gameplay.hidePlayer;
    return camera;
}
}

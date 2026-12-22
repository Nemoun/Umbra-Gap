#pragma once

#include "ThirdPersonCamera.hpp"

namespace umbra {
class CameraSequence {
public:
    void startOpening();
    void startDeparture(const CameraView& start, const CollisionWorld& collision);
    void advance(double seconds, bool skip);
    bool active() const { return time_ < duration_; }
    float progress() const { return duration_ > 0 ? float(time_/duration_) : 1.f; }
    float ambientOffset() const { return float(ambient_); }
    CameraView view(const CameraView& gameplay) const;

private:
    double time_ = 0, duration_ = 0, ambient_ = 0;
    bool departing_ = false;
    float retreat_ = 0;
};
}

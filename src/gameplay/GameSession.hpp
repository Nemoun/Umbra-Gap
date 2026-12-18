#pragma once

#include "../scene/SceneSnapshot.hpp"

#include <optional>

namespace umbra {
enum class SessionState { Title, Playing, Paused, Failed, Escaped };
enum class DetectionKind { Guard, Monitor };

struct DetectionSource {
    DetectionKind kind;
    std::uint32_t id;
};

class GameSession {
public:
    explicit GameSession(bool showTitle) : state_(showTitle ? SessionState::Title : SessionState::Playing) {}
    void restart();
    void togglePause();
    void collect() { carrying_ = true; }
    void step(double seconds, Vec3 player, const Transform& exit, int newAlerts,
              std::optional<DetectionSource> detectedBy);

    SessionState state() const { return state_; }
    bool playing() const { return state_ == SessionState::Playing; }
    bool carrying() const { return carrying_; }
    bool missingExhibit() const { return missingExhibit_; }
    double elapsed() const { return elapsed_; }
    int alerts() const { return alerts_; }
    int detections() const { return detections_; }
    char rank() const;
    bool finished() const { return state_ == SessionState::Failed || state_ == SessionState::Escaped; }
    std::optional<DetectionSource> detectedBy() const { return detectedBy_; }

private:
    SessionState state_;
    bool carrying_ = false;
    bool missingExhibit_ = false;
    double elapsed_ = 0.0;
    int alerts_ = 0;
    int detections_ = 0;
    std::optional<DetectionSource> detectedBy_;
};
}

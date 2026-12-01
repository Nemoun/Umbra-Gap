#pragma once

#include "../scene/SceneSnapshot.hpp"

#include <optional>

namespace umbra {
enum class SessionState { Title, Playing, Paused, Failed, Escaped };

class GameSession {
public:
    explicit GameSession(bool showTitle) : state_(showTitle ? SessionState::Title : SessionState::Playing) {}
    void restart();
    void togglePause();
    void collect() { carrying_ = true; }
    void step(double seconds, Vec3 player, const Transform& exit, int newAlerts,
              std::optional<std::uint32_t> detectedBy);

    SessionState state() const { return state_; }
    bool playing() const { return state_ == SessionState::Playing; }
    bool carrying() const { return carrying_; }
    bool missingExhibit() const { return missingExhibit_; }
    double elapsed() const { return elapsed_; }
    int alerts() const { return alerts_; }
    std::optional<std::uint32_t> detectedBy() const { return detectedBy_; }

private:
    SessionState state_;
    bool carrying_ = false;
    bool missingExhibit_ = false;
    double elapsed_ = 0.0;
    int alerts_ = 0;
    std::optional<std::uint32_t> detectedBy_;
};
}

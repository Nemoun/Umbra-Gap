#include "GameSession.hpp"

#include <cmath>

namespace umbra {
void GameSession::restart() {
    *this = GameSession(false);
}

void GameSession::togglePause() {
    if (state_ == SessionState::Playing) {
        state_ = SessionState::Paused;
    } else if (state_ == SessionState::Paused) {
        state_ = SessionState::Playing;
    }
}

void GameSession::step(double seconds, Vec3 player, const Transform& exit, int newAlerts,
                       std::optional<DetectionSource> detectedBy) {
    if (!playing()) {
        return;
    }
    elapsed_ += seconds;
    alerts_ += newAlerts;
    if (detectedBy) {
        detectedBy_ = detectedBy;
        state_ = SessionState::Failed;
        return;
    }

    const float x = player.x - exit.center.x;
    const float z = player.z - exit.center.z;
    const float c = std::cos(exit.yaw);
    const float s = std::sin(exit.yaw);
    const bool atExit = std::abs(c * x - s * z) <= exit.halfSize.x &&
                        std::abs(player.y - exit.center.y) <= exit.halfSize.y &&
                        std::abs(s * x + c * z) <= exit.halfSize.z;
    missingExhibit_ = atExit && !carrying_;
    if (atExit && carrying_) {
        state_ = SessionState::Escaped;
    }
}
}

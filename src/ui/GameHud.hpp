#pragma once

#include "UiCanvas.hpp"
#include "../app/Settings.hpp"
#include "../gameplay/GuardAI.hpp"
#include "../gameplay/Monitor.hpp"

namespace umbra {
class GameHud {
public:
    enum class Goal { Enter, Workshop, Console, Lifting, Gallery, Collection, Take, Loading, Exit };
    void step(float dt, std::string_view region, bool unlocked, bool lifting, bool carrying,
              const std::vector<GuardAI>& guards, const std::vector<Monitor>& monitors);
    void fadeShake(float dt);
    Vec3 feedback(const Settings& settings) const;
    void draw(UiCanvas& canvas, int width, int height, int scale, float light,
              std::wstring_view prompt, bool debug) const;
    Goal goal() const { return goal_; }
    bool watched() const { return watched_; }
    float alert() const { return alert_; }

private:
    Goal goal_ = Goal::Enter;
    Goal furthest_ = Goal::Enter;
    float check_ = 0;
    float alert_ = 0;
    bool watched_ = false;
    bool armed_ = true;
    float pulse_ = 0;
};
}

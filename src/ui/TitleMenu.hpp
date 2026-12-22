#pragma once

#include "UiCanvas.hpp"
#include "../gameplay/GameSession.hpp"
#include "../app/Input.hpp"
#include "../app/Settings.hpp"
#include "../gameplay/GuardAI.hpp"

namespace umbra {
class Renderer;
class TitleMenu {
public:
    enum class Action { None, Start, Quit, Changed, Resume, Restart, ReturnHome };
    enum class Page { Home, Settings, Controls, Briefing, Pause, Result, Environment };
    Action update(float dt, const InputActions& input, Settings& settings);
    void draw(UiCanvas& canvas, Renderer& renderer, int width, int height, const Settings& options,
              const GameSession& session);
    void showResult() { if (page_ != Page::Result) open(Page::Result); }
    static std::wstring_view detectorName(DetectionSource source);
    void open(Page page, int selected = 0);
    bool briefing() const { return page_ == Page::Briefing; }
    float push() const;
    bool saveFailed = false;
    bool home() const { return page_ == Page::Home; }
    float time() const { return time_; }
    void initialize(const GuardRoute& route);
    void animate(float dt);
    const std::vector<GuardAI>& guards() const { return guards_; }
    CharacterPose guardPose() const { return guardMotion_.pose(); }
    CharacterPose playerPose() const { return playerMotion_.pose(); }
    static constexpr Vec3 feet{7.22f,0,-19.58f};
    static constexpr float yaw = 1.10f;
private:
    void drawHeading(UiCanvas& ui, float cx, float dy, float crestY) const;
    Page page_ = Page::Home, parent_ = Page::Home;
    float pageTime_ = 0;
    int selected_ = 0;
    int pressedRow_ = -1;
    float time_ = 0, press_ = 0;
    std::array<float,14> focus_{1,0,0,0,0};
    std::vector<GuardAI> guards_;
    CharacterMotion playerMotion_, guardMotion_;
};
}

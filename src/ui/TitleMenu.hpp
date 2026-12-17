#pragma once

#include "UiCanvas.hpp"
#include "../app/Input.hpp"
#include "../gameplay/GuardAI.hpp"

namespace umbra {
class TitleMenu {
public:
    enum class Action { None, Start, Quit, Occlusion, Bloom, Volume, Outline };
    enum class Page { Home, Settings, Controls };
    Action update(float dt, const InputActions& input);
    void draw(UiCanvas& canvas, int width, int height, const std::array<bool,4>& options);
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
    Page page_ = Page::Home;
    int selected_ = 0;
    int pressedRow_ = -1;
    float time_ = 0, press_ = 0;
    std::array<float,5> focus_{1,0,0,0,0};
    std::vector<GuardAI> guards_;
    CharacterMotion playerMotion_, guardMotion_;
};
}

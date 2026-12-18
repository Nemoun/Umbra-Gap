#include "GameHud.hpp"

#include "MenuText.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
namespace {
using Goal = GameHud::Goal;
constexpr unsigned ink = 0x172039, cream = 0xfff1ce, gold = 0xffc857, green = 0x65d6bb;
constexpr unsigned blue = 0x8ecfff, orange = 0xff9e45, red = 0xf65463;

Goal nextGoal(char area, bool unlocked, bool lifting, bool carrying) {
    if (carrying) return area == 'I' ? Goal::Exit : Goal::Loading;
    if (lifting) return Goal::Lifting;
    if (!unlocked) {
        if (area == 'A' || area == 'B') return Goal::Enter;
        return area == 'F' ? Goal::Console : Goal::Workshop;
    }
    if (area == 'G') return Goal::Collection;
    if (area == 'H' || area == 'I') return Goal::Take;
    return Goal::Gallery;
}
}

void GameHud::step(float dt, std::string_view region, bool unlocked, bool lifting, bool carrying,
                   const std::vector<GuardAI>& guards, const std::vector<Monitor>& monitors) {
    // Keep the last room's instruction while crossing a shared doorway.
    if (!region.empty() && region.find('/') == std::string_view::npos)
        goal_ = nextGoal(region.front(), unlocked, lifting, carrying);
    else if (carrying && goal_ < Goal::Loading) goal_ = Goal::Loading;
    check_ = std::max(0.f, check_-dt);
    if (goal_ > furthest_) {
        if (goal_ != Goal::Lifting) check_ = .78f;
        furthest_ = goal_;
    }

    alert_ = 0;
    watched_ = false;
    for (const auto& guard : guards) {
        alert_ = std::max(alert_, guard.alert());
        watched_ |= guard.seesPlayer();
    }
    for (const auto& monitor : monitors) {
        alert_ = std::max(alert_, monitor.alert());
        const auto& points = monitor.points();
        watched_ |= monitor.active() && std::find(points.begin(),points.end(),ScanPoint::Visible) != points.end();
    }
    fadeShake(dt);
    // Hysteresis prevents repeated kicks when a player skirts a cone boundary.
    if (alert_ < .55f) armed_ = true;
    if (watched_ && alert_ >= .78f && armed_) {
        pulse_ = .24f;
        armed_ = false;
    }
}

void GameHud::fadeShake(float dt) {
    pulse_ = std::max(0.f, pulse_-dt);
}

Vec3 GameHud::feedback(const Settings& settings) const {
    const float kick = settings.shake ? 2.2f*pulse_/.24f : 0;
    // Warn before the 60% alert count and keep the tint during loss of sight.
    constexpr float onset = .40f;
    const float t = std::clamp((alert_-onset)/(1-onset), 0.f, 1.f);
    const float vignette = settings.vignette ? .52f*t*(2-t) : 0;
    return {kick*std::sin(78*pulse_), .65f*kick*std::cos(57*pulse_), vignette};
}

void GameHud::draw(UiCanvas& ui, int width, int height, int scale, float light,
                   std::wstring_view prompt, bool debug) const {
    using U = UiCanvas;
    const float s = std::min(width/1280.f,height/720.f)*scale*.01f;
    const float w = width/s, h = height/s;
    const auto index = static_cast<std::size_t>(goal_);
    const auto task = width < 1100 || w < 1100 ? menuText::shortGoals[index] : menuText::objectives[index];
    const bool carrying = goal_ >= Goal::Loading;
    const auto main = carrying ? menuText::hud[0] : menuText::mission[1];
    const float wide = 110+std::max(ui.measure(main,23),ui.measure(task,19));
    ui.begin(w,h);
    ui.box(18,22,wide,84,18,ink,.72f);
    ui.box(18,18,wide,84,18,ink);
    ui.box(21,21,wide-6,78,15,cream);
    ui.box(32,36,48,48,15,ink);
    if (check_ > 0) {
        ui.box(36,40,40,40,std::min(1.f,(.78f-check_)/.19f),green,1,U::Tick);
    } else {
        ui.box(37,41,38,38,0,carrying ? green : gold,1,U::Vase);
        if (carrying) {
            ui.box(62,65,22,22,11,green);
            ui.box(64,67,18,18,1,ink,1,U::Tick);
        }
    }
    ui.text(main,91,54,23,ink);
    ui.text(task,91,84,19,0x35355f);

    const float y = h-66;
    const unsigned tint = alert_ >= .78f ? red : (watched_ || alert_ > 0) ? orange : blue;
    ui.box(16,y-46,92,96,46,ink,.85f);
    ui.box(16,y-46,92,92,46,ink);
    ui.box(17,y-45,90,90,1,0x414866,1,U::Arc);
    if (alert_ > 0) ui.box(17,y-45,90,90,alert_,tint,1,U::Arc);
    const unsigned moon = light >= .95f ? gold : blue;
    ui.box(31,y-31,62,62,std::clamp(light,0.f,1.f),moon,1,U::Phase);
    if (light >= .95f) ui.box(71,y-32,23,23,0,cream,1,U::Star);
    if (watched_) {
        ui.box(105,y-20,56,40,17,ink);
        ui.box(114,y-19,38,38,0,tint,1,U::Eye);
    }
    if (!prompt.empty()) {
        const float length = ui.measure(prompt,19)+38;
        const float x = debug ? w-length-18 : (w-length)/2;
        const float top = debug ? 18 : h-79;
        ui.box(x,top,length,46,14,ink,.96f);
        ui.text(prompt,x+length/2,top+30,19,cream,0,true);
    }
    ui.flush();
}
}

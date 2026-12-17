#include "TitleMenu.hpp"

#include "MenuText.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
namespace {
constexpr unsigned ink = 0x10172e, gold = 0xffc857, cream = 0xfff1ce, mint = 0x65d6bb;
struct Layout {
    float w, h, x, y;
    Layout(float aspect, TitleMenu::Page page) {
        h = std::max(1080.f, 810.f/aspect);
        w = h*aspect;
        x = std::min(w*.43f, 365.f + std::max(0.f,w-1920.f)*.15f);
        y = (h-1080)*.5f;
        if (page == TitleMenu::Page::Controls) x = std::max(382.f,x);
    }
};
float rowY(TitleMenu::Page page, int i) {
    if (page == TitleMenu::Page::Controls) return 831;
    return page == TitleMenu::Page::Home ? 488.f+i*109 : 410.f+i*104;
}
}

void TitleMenu::initialize(const GuardRoute& source) {
    auto route = source;
    route.waypoints = {{10.45f,0,-14.2f},{10.45f,0,-19.9f}};
    guards_.emplace_back(route);
    guards_.front().advancePatrol(.85f);
    animate(1.f/60);
}

void TitleMenu::animate(float dt) {
    auto& guard = guards_.front();
    const auto before = guard.position();
    guard.advancePatrol(dt*.72f);
    const auto p = guard.position();
    MotionInput walk{p,{p.x-before.x,0,p.z-before.z},guard.yaw()};
    walk.guard = walk.lamp = true;
    guardMotion_.animate(walk,dt);
    playerMotion_.animate({feet,{},yaw},dt);
}

TitleMenu::Action TitleMenu::update(float dt, const InputActions& input) {
    time_ += dt;
    press_ = std::max(0.f, press_-dt);
    const Layout layout(input.aspect, page_);
    const int count = home() ? 4 : page_ == Page::Settings ? 5 : 1;
    const auto leave = [&]() {
        selected_ = page_ == Page::Settings ? 1 : 2;
        page_ = Page::Home;
        focus_.fill(0);
    };
    if (input.pause && !home()) {
        pressedRow_ = -1;
        leave();
        return Action::None;
    }
    if (input.menuStep) selected_ = (selected_ + input.menuStep + count)%count;
    int hovered = -1;
    if (input.pointerMoved || input.click || pressedRow_ >= 0) {
        const float x = input.pointerX*layout.w-layout.x;
        const float y = input.pointerY*layout.h-layout.y;
        for (int i=0; i<count; ++i) {
            const float scale = 1+.04f*focus_[i];
            if (std::abs(x) < 202*scale && std::abs(y-rowY(page_,i)) < 41*scale) {
                selected_ = i;
                hovered = i;
            }
        }
    }
    for (int i=0; i<count; ++i)
        focus_[i] += ((i==selected_ ? 1.f : 0.f)-focus_[i])*(1-std::exp(-dt*23));
    if (input.click) pressedRow_ = hovered;
    const bool pressed = pressedRow_ >= 0 && pressedRow_ == hovered;
    const bool clicked = pressed && !input.mouseDown;
    if (!input.mouseDown) pressedRow_ = -1;
    if (pressed || input.confirm) press_ = .11f;
    if (!clicked && !input.confirm) return Action::None;
    if (home()) {
        if (selected_ == 0) return Action::Start;
        if (selected_ == 3) return Action::Quit;
        press_ = 0;
        page_ = selected_ == 1 ? Page::Settings : Page::Controls;
        selected_ = 0;
        focus_.fill(0);
    } else if (page_ == Page::Controls || selected_ == 4) {
        leave();
    } else {
        constexpr Action options[]{Action::Occlusion,Action::Bloom,Action::Volume,Action::Outline};
        return options[selected_];
    }
    return Action::None;
}

void TitleMenu::draw(UiCanvas& ui, int width, int height, const std::array<bool,4>& options) {
    using namespace menuText;
    using U = UiCanvas;
    const Layout l(float(width)/height,page_);
    const float cx = l.x, dy = l.y;
    ui.begin(l.w,l.h);
    ui.box(0,0,l.w,l.h,std::min(l.w,cx+760),ink,.99f,U::Shade);
    if (!home()) ui.box(0,0,l.w,l.h,0,ink,.46f);
    const auto star = [&](float x, float y, float r, float alpha) {
        ui.box(x-r,dy+y-r,2*r,2*r,0,gold,alpha,U::Star);
    };
    for (int i=1; i<=43; ++i) {
        const float x = float((i*137)%728);
        star(x,float((i*i*19)%1040),i%5+2,.47f+.2f*std::sin(time_*1.4f+i));
    }
    const float crestY = home() ? 121.f : 168.f;
    ui.box(cx-49,dy+crestY-49,98,98,0,gold,1,U::Moon);
    star(cx+13,crestY-8,22,1);
    for (int side : {-1,1}) {
        ui.box(cx+side*111-46,dy+crestY,92,2,1,gold,.65f);
        star(cx+side*172,crestY,11,1);
    }
    if (home()) {
        ui.text(title,cx,dy+350,186,cream,12,true,true);
        ui.text(L"UMBRA GAP",cx,dy+417,38,gold,12,true);
    } else {
        ui.text(menuText::home[page_==Page::Settings ? 1 : 2],cx,dy+318,66,cream,6,true);
    }
    if (page_ == Page::Controls) {
        ui.box(cx-360,dy+371,720,379,21,ink,.90f);
        for (int i=0; i<6; ++i)
            ui.text(controls[i],cx-322,dy+430+i*55,i==5?26:29,i==5?gold:cream);
    }
    const int count = home() ? 4 : page_ == Page::Settings ? 5 : 1;
    for (int i=0; i<count; ++i) {
        const float focus = focus_[i], half = 202*(1+.04f*focus);
        const float y = dy+rowY(page_,i)+(selected_==i ? press_*44 : 0);
        const bool active = i==selected_;
        ui.box(cx-half-4,y-45,2*half+8,97,23,ink);
        ui.box(cx-half,y-41,2*half,88,19,active ? 0xc47d29 : 0x9897ad);
        ui.box(cx-half,y-41,2*half,82,19,active ? gold : cream);
        ui.box(cx-half+16,y-39,2*half-32,3,1,0xffffff,.53f);
        if (active) {
            star(cx-half-31,y-dy,18,1);
            star(cx+half+31,y-dy,18,1);
        }
        if (home()) {
            ui.box(cx-149,y-20,40,40,0,ink,1,U::Shape(int(U::Play)+i));
            ui.box(cx-87,y-19,2,38,1,ink,.24f);
            ui.text(menuText::home[i],cx+33,y+13,34,ink,6,true);
        } else if (page_ == Page::Settings && i<4) {
            ui.text(settings[i],cx-159,y+12,30,ink,2);
            ui.box(cx+80,y-25,91,50,18,ink);
            ui.text(options[i] ? on : off,cx+125,y+10,27,options[i]?mint:cream,0,true);
        } else ui.text(back,cx,y+13,34,ink,5,true);
    }
    const auto hint = [&](float x, Text key, Text label, float w) {
        ui.box(x,dy+967,w,39,9,0xd7ddef,.94f);
        ui.text(key,x+w*.5f,dy+995,22,ink,0,true);
        ui.text(label,x+w+11,dy+996,23,cream);
    };
    if (page_ != Page::Controls) hint(cx-213,L"W S",menuText::select,59);
    hint(cx-68,L"Enter",confirm,82);
    hint(cx+97,home() ? L"Esc / X" : L"Esc",home() ? quit : back,home() ? 92 : 59);
    ui.flush();
}
}

#include "TitleMenu.hpp"

#include "MenuText.hpp"
#include "../render/Renderer.hpp"

#include <algorithm>
#include <cmath>

namespace umbra {
namespace {
constexpr unsigned ink = 0x10172e, gold = 0xffc857, cream = 0xfff1ce, mint = 0x65d6bb;
bool isCompact(TitleMenu::Page page) {
    return page == TitleMenu::Page::Settings || page == TitleMenu::Page::Environment;
}
struct Layout {
    float w, h, x, y;
    Layout(float aspect, TitleMenu::Page page) {
        h = std::max(1080.f, 810.f/aspect);
        w = h*aspect;
        x = std::min(w*.43f, 365.f + std::max(0.f,w-1920.f)*.15f);
        y = (h-1080)*.5f;
        if (page == TitleMenu::Page::Pause || isCompact(page) ||
            page == TitleMenu::Page::Briefing || page == TitleMenu::Page::Result) x = w/2;
        if (page == TitleMenu::Page::Controls) x = std::max(382.f,x);
    }
};
float rowY(TitleMenu::Page page, int i) {
    if (page == TitleMenu::Page::Settings) return 161+i*62;
    if (page == TitleMenu::Page::Environment) return 154+i*55;
    if (page == TitleMenu::Page::Pause) return 316+i*107;
    if (page == TitleMenu::Page::Result) return 653+i*107;
    if (page == TitleMenu::Page::Briefing) return 840;
    if (page == TitleMenu::Page::Controls) return 831;
    return 488.f+i*109;
}
int rows(TitleMenu::Page page) {
    if (page == TitleMenu::Page::Environment) return int(menuText::environmentItems.size());
    if (page == TitleMenu::Page::Settings) return int(menuText::settings.size());
    if (page == TitleMenu::Page::Pause) return int(menuText::pauseItems.size());
    if (page == TitleMenu::Page::Result) return 3;
    return page == TitleMenu::Page::Home ? 4 : 1;
}
constexpr bool EnvironmentOptions::*environmentFlags[] = {
    &EnvironmentOptions::moths, &EnvironmentOptions::fireflies, &EnvironmentOptions::dust,
    &EnvironmentOptions::leaves, &EnvironmentOptions::fountain,
    &EnvironmentOptions::wind, &EnvironmentOptions::scatter, &EnvironmentOptions::dragDust,
    &EnvironmentOptions::grading, &EnvironmentOptions::moonDust, &EnvironmentOptions::exhibitGlow,
    &EnvironmentOptions::opening, &EnvironmentOptions::departure, &EnvironmentOptions::ambience
};
constexpr bool Settings::*flags[] = {
    &Settings::ambientOcclusion, &Settings::bloom, &Settings::volumetric, &Settings::outline,
    &Settings::fullscreen, nullptr, nullptr, &Settings::sound, &Settings::vignette, &Settings::shake
};
void adjust(Settings& options, int row, int direction) {
    if (row == 10) options = {};
    else if (flags[row]) options.*flags[row] ^= true;
    else {
        const int low = row==5 ? 50 : 80, high = row==5 ? 200 : 130;
        auto& value = row==5 ? options.sensitivity : options.hudScale;
        value += direction*10;
        if (value < low) value = high;
        if (value > high) value = low;
    }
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

void TitleMenu::open(Page page, int selected) {
    if ((page == Page::Settings && page_ != Page::Environment) || page == Page::Controls) parent_ = page_;
    page_ = page;
    selected_ = selected;
    pressedRow_ = -1;
    pageTime_ = press_ = 0;
    focus_.fill(0);
    focus_[selected] = 1;
}

float TitleMenu::push() const {
    const float t = briefing() ? std::min(pageTime_/.65f, 1.f) : 0;
    return t*t*(3-2*t);
}

TitleMenu::Action TitleMenu::update(float dt, const InputActions& input, Settings& settings) {
    time_ += dt;
    pageTime_ += dt;
    press_ = std::max(0.f, press_-dt);
    const Layout layout(input.aspect, page_);
    const int count = rows(page_);
    const auto leave = [&]() {
        if (page_ == Page::Environment) {
            open(Page::Settings,11);
            return;
        }
        const int row = page_ == Page::Settings ? 1 : 2;
        open(parent_, row + (parent_ == Page::Pause ? 1 : 0));
    };
    if (input.pause) {
        if (page_ == Page::Result) return Action::ReturnHome;
        if (page_ == Page::Pause) return Action::Resume;
        if (briefing()) open(Page::Home);
        else if (!home()) leave();
        return Action::None;
    }
    if ((page_ == Page::Pause || page_ == Page::Result) && input.resetScene) return Action::Restart;
    if (input.menuStep) selected_ = (selected_ + input.menuStep + count)%count;
    int hovered = -1;
    if (input.pointerMoved || input.click || pressedRow_ >= 0) {
        const float x = input.pointerX*layout.w-layout.x;
        const float y = input.pointerY*layout.h-layout.y;
        for (int i=0; i<count; ++i) {
            const float scale = 1+.04f*focus_[i];
            const bool compact = isCompact(page_);
            if (std::abs(x) < (compact ? 303 : 202)*scale &&
                std::abs(y-rowY(page_,i)) < (page_ == Page::Environment ? 19 : compact ? 23 : 41)) {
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
    const bool environment = page_ == Page::Environment;
    const bool changing = (environment ? selected_ < count-1 : page_ == Page::Settings && selected_ < 10) && input.adjust;
    if (!clicked && !input.confirm && !changing) return Action::None;
    if (briefing()) return Action::Start;
    if (page_ == Page::Result)
        return selected_ == 0 ? Action::Restart : selected_ == 1 ? Action::ReturnHome : Action::Quit;
    if (home()) {
        if (selected_ == 3) return Action::Quit;
        open(selected_ == 0 ? Page::Briefing : selected_ == 1 ? Page::Settings : Page::Controls);
    } else if (page_ == Page::Pause) {
        if (selected_ == 0) return Action::Resume;
        if (selected_ == 1) return Action::Restart;
        if (selected_ == 4) return Action::ReturnHome;
        if (selected_ == 5) return Action::Quit;
        open(selected_ == 2 ? Page::Settings : Page::Controls);
    } else if (page_ == Page::Controls || selected_ == count-1) {
        leave();
    } else if (environment) {
        settings.environment.*environmentFlags[selected_] ^= true;
        return Action::Changed;
    } else if (selected_ == 11) {
        open(Page::Environment);
    } else {
        const float relativeX = input.pointerX*layout.w-layout.x;
        const bool decrease = clicked && relativeX >= 85 && relativeX < 173;
        adjust(settings, selected_, changing ? input.adjust : decrease ? -1 : 1);
        return Action::Changed;
    }
    return Action::None;
}

std::wstring_view TitleMenu::detectorName(DetectionSource source) {
    const auto& names = menuText::detectors;
    if (source.kind == DetectionKind::Monitor)
        return names[source.id == 200 ? 5 : source.id == 201 ? 6 : 8];
    return names[source.id >= 100 && source.id <= 104 ? source.id-100 : 7];
}

void TitleMenu::draw(UiCanvas& ui, Renderer& renderer, int width, int height, const Settings& options,
                     const GameSession& session) {
    using namespace menuText;
    using U = UiCanvas;
    const Layout l(float(width)/height,page_);
    const float cx = l.x, dy = l.y;
    ui.begin(l.w,l.h);
    const bool compact = isCompact(page_);
    const bool environment = page_ == Page::Environment;
    const float opacity = briefing() ? push() : 1;
    if (home() || page_ == Page::Controls)
        ui.box(0,0,l.w,l.h,std::min(l.w,cx+760),ink,.99f,U::Shade);
    if (!home()) ui.box(0,0,l.w,l.h,0,ink,briefing() ? .74f : .64f);
    const auto star = [&](float x, float y, float r, float alpha) {
        ui.box(x-r,dy+y-r,2*r,2*r,0,gold,alpha,U::Star);
    };
    for (int i=1; i<=43; ++i) {
        const float x = float((i*137)%728);
        star(x,float((i*i*19)%1040),i%5+2,.47f+.2f*std::sin(time_*1.4f+i));
    }
    const float crestY = home() ? 121.f : 168.f;
    if (briefing()) {
        ui.box(cx-373,dy+100,746,838,38,ink);
        ui.box(cx-366,dy+107,732,816,32,cream);
        ui.box(cx-355,dy+118,710,795,26,0x35355f);
        ui.text(mission[0],cx,dy+207,59,cream,8,true);
        ui.box(cx-179,dy+239,358,300,90,ink,.8f);
        star(cx-226,318,24,1);
        star(cx+219,443,16,1);
        ui.flush(opacity);
        const float scale = height/l.h;
        renderer.drawMissionVase(width,height,int((cx-147)*scale),int((dy+241)*scale),
                                 int(294*scale),time_*.72f,opacity);
        ui.begin(l.w,l.h);
        for (int i=0; i<2; ++i) {
            const float y = dy+605+i*66;
            ui.box(cx-245,y-36,103,48,14,i ? mint : gold);
            ui.text(mission[5+i],cx-194,y,29,ink,3,true);
            ui.text(mission[1+i],cx-105,y,40,cream,3);
        }
        ui.text(mission[3],cx,dy+753,29,cream,0,true);
    } else if (page_ == Page::Result) {
        const bool won = session.state() == SessionState::Escaped;
        const unsigned accent = won ? mint : 0xff9279;
        ui.box(cx-367,dy+85,734,478,40,ink);
        ui.box(cx-360,dy+92,720,455,34,accent);
        ui.box(cx-351,dy+101,702,437,28,0x303257);
        ui.text(results[won ? 1 : 0],cx,dy+191,61,cream,8,true);
        for (int side : {-1,1}) star(cx+side*204,166,21,1);
        if (won) {
            const char rank = session.rank();
            ui.box(cx-248,dy+218,194,174,56,ink);
            ui.flush();
            const float scale = height/l.h;
            renderer.drawMissionVase(width,height,int((cx-235)*scale),int((dy+220)*scale),
                                     int(168*scale),time_*.72f,1);
            ui.begin(l.w,l.h);
            ui.text(std::wstring(1,rank),cx+116,dy+320,114,gold,0,true);
            ui.text(ranks[rank=='S' ? 0 : rank-'A'+1],cx+116,dy+375,37,cream,5,true);
        } else {
            ui.box(cx-44,dy+225,88,88,0,accent,1,U::Eye);
            ui.text(std::wstring(detectorName(*session.detectedBy()))+std::wstring(results[8]),
                    cx,dy+374,38,accent,2,true);
        }
        const auto hundredths = std::llround(session.elapsed()*100);
        const int seconds = int(hundredths/100);
        const auto digits = [](int n) { return (n<10 ? L"0" : L"")+std::to_wstring(n); };
        const std::array<std::wstring,3> values{
            digits(seconds/60)+L":"+digits(seconds%60)+L"."+digits(int(hundredths%100)),
            std::to_wstring(session.alerts())+std::wstring(results[7]),
            std::to_wstring(session.detections())+std::wstring(results[7])};
        for (int i=0; i<3; ++i) {
            const float x = cx+(i-1)*218;
            ui.box(x-103,dy+413,206,105,16,ink);
            ui.text(results[4+i],x,dy+450,25,cream,1,true);
            ui.text(values[i],x,dy+498,std::min(38.f,184.f/ui.measure(values[i],1)),accent,0,true);
        }
    } else if (compact || page_ == Page::Pause) {
        const float y = compact ? 92 : 206;
        ui.text(environment ? settings[11] : compact ? menuText::home[1] : mission[7],cx,dy+y,64,cream,7,true);
        for (int side : {-1,1}) star(cx+side*205,y-24,24,1);
    } else {
        drawHeading(ui,cx,dy,crestY);
    }
    const int count = rows(page_);
    for (int i=0; i<count; ++i) {
        const float focus = focus_[i], half = (compact ? 303 : 202)*(1+.04f*focus);
        const float y = dy+rowY(page_,i)+(selected_==i ? press_*44 : 0);
        const bool active = i==selected_;
        const float h = environment ? 19 : compact ? 23 : 41;
        ui.box(cx-half-4,y-h-4,2*half+8,2*h+15,19,ink);
        ui.box(cx-half,y-h,2*half,2*h+6,15,active ? 0xc47d29 : 0x9897ad);
        ui.box(cx-half,y-h,2*half,2*h,15,active ? gold : cream);
        ui.box(cx-half+16,y-h+2,2*half-32,3,1,0xffffff,.53f);
        if (active) {
            star(cx-half-31,y-dy,18,1);
            star(cx+half+31,y-dy,18,1);
        }
        if (home()) {
            ui.box(cx-149,y-20,40,40,0,ink,1,U::Shape(int(U::Play)+i));
            ui.box(cx-87,y-19,2,38,1,ink,.24f);
            ui.text(menuText::home[i],cx+33,y+13,34,ink,6,true);
        } else if (compact && i<(environment ? count-1 : 10)) {
            ui.text(environment ? environmentItems[i] : settings[i],cx-257,y+10,28,ink,2);
            ui.box(cx+85,y-17,176,34,13,ink);
            if (environment || flags[i]) {
                const bool enabled = environment ? options.environment.*environmentFlags[i] : options.*flags[i];
                ui.text(enabled ? on : off,cx+173,y+10,26,enabled?mint:cream,0,true);
            } else {
                const int value = i==5 ? options.sensitivity : options.hudScale;
                ui.text(L"< "+std::to_wstring(value)+L"% >",cx+173,y+10,25,mint,0,true);
            }
        } else {
            const Text label = briefing() ? mission[4] : environment ? environmentItems[i] : compact ? settings[i] :
                               page_ == Page::Pause ? pauseItems[i] :
                               page_ == Page::Result ? (i ? pauseItems[i+3] :
                                   results[session.state()==SessionState::Escaped ? 3 : 2]) : back;
            ui.text(label,cx,y+(compact?10:13),compact?28:34,ink,5,true);
        }
    }
    const auto hint = [&](float x, Text key, Text label, float w) {
        ui.box(x,dy+967,w,39,9,0xd7ddef,.94f);
        ui.text(key,x+w*.5f,dy+995,22,ink,0,true);
        ui.text(label,x+w+11,dy+996,23,cream);
    };
    if (compact && saveFailed) ui.text(mission[8],cx,dy+1053,25,0xff9e45,0,true);
    if (home()) {
        hint(cx-213,L"W S",menuText::select,59);
        hint(cx-68,L"Enter",confirm,82);
        hint(cx+97,L"Esc / X",quit,92);
    } else {
        const bool single = briefing() || page_ == Page::Controls;
        const float start = cx-(single ? 200 : 273);
        if (!single) hint(start,L"W S",menuText::select,59);
        const float x = start+(single ? 0 : 145);
        hint(x,L"Enter",confirm,82);
        hint(x+165,L"Esc",back,59);
        hint(x+306,L"X",quit,39);
    }
    ui.flush(opacity);
}

void TitleMenu::drawHeading(UiCanvas& ui, float cx, float dy, float crestY) const {
    using namespace menuText;
    using U = UiCanvas;
    const auto star = [&](float x, float y, float r, float alpha) {
        ui.box(x-r,dy+y-r,2*r,2*r,0,gold,alpha,U::Star);
    };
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
        ui.text(menuText::home[2],cx,dy+318,66,cream,6,true);
        ui.box(cx-360,dy+371,720,379,21,ink,.90f);
        for (int i=0; i<6; ++i)
            ui.text(controls[i],cx-322,dy+430+i*55,i==5?26:29,i==5?gold:cream);
    }
}
}

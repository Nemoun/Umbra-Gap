#include "app/Application.hpp"
#include "ui/MenuText.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace umbra {
namespace {
constexpr double fixedStep = 1.0 / 60.0;
void saveFrame(const char* filename, int width, int height, const std::vector<unsigned char>& pixels) {
    BITMAPINFOHEADER info{};
    info.biSize = sizeof(info);
    info.biWidth = width;
    info.biHeight = height;
    info.biPlanes = 1;
    info.biBitCount = 32;
    BITMAPFILEHEADER header{};
    header.bfType = 0x4d42;
    header.bfOffBits = sizeof(header) + sizeof(info);
    header.bfSize = header.bfOffBits + static_cast<DWORD>(pixels.size());
    std::ofstream file(filename, std::ios::binary);
    file.write(reinterpret_cast<const char*>(&header), sizeof(header));
    file.write(reinterpret_cast<const char*>(&info), sizeof(info));
    if (!file.write(reinterpret_cast<const char*>(pixels.data()), pixels.size()))
        throw std::runtime_error("Cannot save comparison frame");
}

int readGreen(int x, int y) {
    std::array<unsigned char, 4> pixel{};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
    return pixel[1];
}

}

void Application::verifyMilestone31a() {
    const auto checkWrap = [&](std::wstring_view text) {
        const auto lines = canvas_.wrap(text, 29, 260);
        std::wstring joined;
        for (auto line : lines) {
            if (canvas_.measure(line, 29) > 260) throw std::runtime_error("Wrapped line overflow");
            joined += line;
        }
        const auto compact = [](std::wstring s) {
            s.erase(std::remove(s.begin(), s.end(), L' '), s.end());
            return s;
        };
        if (lines.size() < 2 || compact(joined) != compact(std::wstring(text)))
            throw std::runtime_error("Lost text during wrap");
    };
    checkWrap(L"Unlock the display case in the workshop");
    checkWrap(menuText::controls[5]);

    auto window = window_.handle();
    glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
    const auto capture = [&](const char* file, int width, int height) {
        glfwSetWindowSize(window, width, height);
        glfwPollEvents();
        int w,h;
        glfwGetFramebufferSize(window, &w, &h);
        if (w != width || h != height) throw std::runtime_error("Framebuffer size mismatch");
        drawScreen(w,h);
        std::vector<unsigned char> pixels(w*h*4);
        glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Title rendering failed");
        if (session_.state() == SessionState::Title && titleMenu_.home()) {
            // Sample the gold fill to the left of the play glyph, away from its outline.
            const int offset = ((h-1-h*488/1080)*w + w*190/1920)*4;
            if (pixels[offset+2] < 230 || pixels[offset+1] < 170 || pixels[offset] > 125)
                throw std::runtime_error("Selected button not rendered at the expected position");
        }
        saveFrame(file,w,h,pixels);
    };
    const auto spawn = player_.position();
    const auto guard = guards_.front().position();
    const auto patrol = titleMenu_.guards().front().position();
    capture("title720.bmp",1280,720);
    for (int i=0; i<90; ++i) advance(fixedStep,{});
    capture("title1080.bmp",1920,1080);
    capture("title1440.bmp",2560,1440);
    if (titleMenu_.guards().front().position().z == patrol.z || guard.z != guards_.front().position().z ||
        guard.x != guards_.front().position().x || guards_.front().alert() || session_.elapsed() ||
        session_.alerts() || spawn.x != player_.position().x || spawn.z != player_.position().z)
        throw std::runtime_error("Menu patrol or gameplay isolation failed");

    InputActions enter, down, back, click;
    enter.confirm = back.pause = click.click = true;
    down.menuStep = 1;
    click.pointerX = 365.f/1920;
    click.pointerY = 706.f/1080;
    if (!shouldQuit(back)) throw std::runtime_error("Title Esc did not quit");
    advance(fixedStep,down);
    advance(fixedStep,enter);
    if (shouldQuit(back)) throw std::runtime_error("Settings Esc should return");
    const bool ao = postEffects_.ambientOcclusion;
    advance(fixedStep,enter);
    if (ao == postEffects_.ambientOcclusion) throw std::runtime_error("Settings ignored");
    advance(fixedStep,enter);
    for (int i=0; i<12; ++i) advance(fixedStep,{});
    capture("settings.bmp",1280,720);
    advance(fixedStep,back);
    click.mouseDown = true;
    advance(fixedStep,click);
    if (!titleMenu_.home()) throw std::runtime_error("Mouse activated before release");
    click.mouseDown = click.click = false;
    advance(fixedStep,click);
    if (shouldQuit(back)) throw std::runtime_error("Controls click failed");
    for (int i=0; i<12; ++i) advance(fixedStep,{});
    capture("controls.bmp",960,720);
    advance(fixedStep,back);
    click.click = true;
    click.pointerY = 815.f/1080;
    advance(fixedStep,click);
    if (!glfwWindowShouldClose(window)) throw std::runtime_error("Quit button ignored");
    glfwSetWindowShouldClose(window, GLFW_FALSE);
    advance(fixedStep,down);
    advance(fixedStep,enter);
    if (!titleMenu_.briefing() || session_.playing() || session_.elapsed())
        throw std::runtime_error("Missing mission briefing");
    advance(fixedStep,enter);
    advance(fixedStep,enter); // Skip camera sequence.
    if (!session_.playing() || session_.elapsed()) throw std::runtime_error("Title start failed");
    capture("started.bmp",960,540);
}

void Application::verifyMilestone31b() {
    const auto require = [](bool ok, const char* message) {
        if (!ok) throw std::runtime_error(message);
    };
    auto window = window_.handle();
    glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
    const auto capture = [&](const char* name, int width, int height) {
        glfwSetWindowSize(window,width,height);
        glfwPollEvents();
        int w,h;
        glfwGetFramebufferSize(window,&w,&h);
        require(w==width && h==height, "M31b framebuffer size mismatch");
        drawScreen(w,h);
        std::vector<unsigned char> data(w*h*4);
        glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,data.data());
        require(!glGetError(), "M31b rendering error");
        if (name) saveFrame(name,w,h,data);
        return data;
    };
    const auto wait = [&](int frames) {
        for (int i=0; i<frames; ++i) advance(fixedStep,{});
    };
    InputActions enter, esc, down, reset, quit;
    enter.confirm = esc.pause = reset.resetScene = quit.quit = true;
    down.menuStep = 1;
    const auto select = [&](int offset) {
        for (int i=0; i<offset; ++i) advance(fixedStep,down);
        advance(fixedStep,enter);
    };
    const auto spawn = player_.position();
    const auto restarted = [&]() {
        return session_.playing() && !session_.elapsed() && !session_.alerts() && !session_.carrying() &&
               player_.position().x == spawn.x && player_.position().z == spawn.z;
    };
    select(0);
    require(titleMenu_.briefing() && !shouldQuit(esc) && shouldQuit(quit), "M31b briefing navigation");
    advance(fixedStep,esc);
    require(titleMenu_.home(), "M31b briefing back");
    select(0);
    wait(60);
    const auto first = capture("mission720.bmp",1280,720);
    wait(60);
    const auto second = capture(nullptr,1280,720);
    int changed = 0;
    for (int y=430; y<490; ++y) for (int x=602; x<678; ++x) {
        const auto i = (y*1280+x)*4;
        if (std::abs(int(first[i+1])-second[i+1])>8) ++changed;
    }
    require(changed>40, "M31b rotating vase missing");
    capture("mission1080.bmp",1920,1080);
    capture("mission1440.bmp",2560,1440);
    require(!session_.elapsed() && !session_.playing() && !session_.alerts(), "M31b briefing advanced clock");
    select(0);
    advance(fixedStep,enter); // Skip camera sequence.
    require(restarted(), "M31b initial spawn");
    wait(30);
    advance(fixedStep,esc);
    const auto elapsed = session_.elapsed();
    const auto patrol = guards_[1].position();
    require(elapsed>0 && shouldQuit(quit) && session_.state()==SessionState::Paused, "M31b pause");
    capture("pause.bmp",1280,720);
    select(2);
    settingsFile_ = std::filesystem::current_path() / "m31b-test" / "settings.json";
    for (int i=0; i<10; ++i) {
        if (i) advance(fixedStep,down);
        advance(fixedStep,enter);
    }
    wait(30);
    const auto saved = Settings::load(settingsFile_);
    require(!titleMenu_.saveFailed && !saved.ambientOcclusion && !saved.bloom && !saved.volumetric &&
            !saved.outline && saved.fullscreen && !saved.sound && !saved.shake && !saved.vignette &&
            saved.hudScale==110 && saved.sensitivity==110, "M31b settings round trip");
    require(std::abs(panel_.hudScale-1.1f)<.001f && !outline_ && !volumetricLighting_ &&
            !postEffects_.bloom && !postEffects_.ambientOcclusion, "M31b settings not applied");
    capture("options.bmp",960,540);
    select(1);
    const auto defaults = Settings::load(settingsFile_);
    require(defaults.ambientOcclusion && defaults.bloom && defaults.volumetric && defaults.outline &&
            !defaults.fullscreen && defaults.sound && defaults.shake && defaults.vignette &&
            defaults.hudScale==100 && defaults.sensitivity==100, "M31b restore defaults");
    advance(fixedStep,esc);
    select(1);
    wait(30);
    advance(fixedStep,esc);
    require(session_.state()==SessionState::Paused && session_.elapsed()==elapsed &&
            patrol.x==guards_[1].position().x && patrol.z==guards_[1].position().z, "M31b submenus advanced play");
    advance(fixedStep,esc);
    require(session_.playing() && session_.elapsed()==elapsed, "M31b resume");
    advance(fixedStep,esc);
    select(1);
    require(restarted(), "M31b restart via pause");
    advance(fixedStep,esc);
    select(2);
    InputActions right, mouse;
    right.adjust = 1;
    select(5);
    advance(fixedStep,right);
    advance(fixedStep,esc);
    advance(fixedStep,esc);
    auto expected = camera_;
    mouse.lookX = 50;
    expected.orbit(60,0);
    advance(fixedStep,mouse);
    require(std::abs(camera_.horizontalForward().x-expected.horizontalForward().x)<.0001f,
            "M31b mouse sensitivity");
    wait(10);
    advance(fixedStep,reset);
    require(restarted(), "M31b R restart");
    session_.step(fixedStep,spawn,world_.definition().exit,1,DetectionSource{DetectionKind::Guard,100});
    require(session_.state()==SessionState::Failed, "M31b missing failure");
    select(0);
    require(restarted(), "M31b retry");
    session_.collect();
    advance(fixedStep,esc);
    select(4);
    require(titleMenu_.home() && session_.state()==SessionState::Title && !session_.carrying(),
            "M31b return home");
    select(0);
    require(titleMenu_.briefing(), "M31b missing second briefing");
    select(0);
    advance(fixedStep,enter); // Skip camera sequence.
    require(restarted(), "M31b second spawn");
    advance(fixedStep,esc);
    select(5);
    require(glfwWindowShouldClose(window), "M31b pause quit");
}

void Application::verifyMilestone31c() {
    const auto require = [](bool ok, const char* error) {
        if (!ok) throw std::runtime_error(error);
    };
    auto window = window_.handle();
    glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
    InputActions enter, debug, probes, cache, reset;
    enter.confirm = debug.toggleDebug = probes.toggleExposure = cache.toggleShadowCaching = reset.resetScene = true;
    advance(fixedStep,enter);
    advance(fixedStep,enter);
    advance(fixedStep,enter); // Skip camera sequence.
    advance(fixedStep,{});
    const auto capture = [&](const char* file, int w, int h) {
        glfwSetWindowSize(window,w,h);
        glfwPollEvents();
        int width,height;
        glfwGetFramebufferSize(window,&width,&height);
        require(w==width && h==height,"M31c framebuffer mismatch");
        drawScreen(w,h);
        std::vector<unsigned char> pixels(w*h*4);
        glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        require(!glGetError(),"M31c GL error");
        if (file) saveFrame(file,w,h,pixels);
        return pixels;
    };
    const auto title = [&]() {
        updateExposureTitle(10);
        return std::string(glfwGetWindowTitle(window));
    };
    const auto plain = title();
    require(!showDebug_ && plain=="Umbra Gap | Museum v2","M31c debug visible by default");
    capture("hud720.bmp",1280,720);
    capture("hud1080.bmp",1920,1080);
    capture("hud1440.bmp",2560,1440);
    advance(0,probes);
    advance(0,cache);
    require(title()==plain,"M31c diagnostics leaked via F3/F6");
    advance(0,debug);
    const auto stats = title();
    require(stats.find("Cache off")!=std::string::npos && stats.find("GPU")!=std::string::npos &&
            stats.find("(H ")!=std::string::npos,"M31c debug readings missing");
    capture("hud-debug.bmp",1280,720);
    advance(0,debug);
    require(title()==plain,"M31c stale debug readings");
    advance(0,cache);
    advance(0,probes);

    using Goal = GameHud::Goal;
    const auto checkGoal = [&](const char* area, bool open, bool lifting, bool held, Goal expected) {
        hud_.step(float(fixedStep),area,open,lifting,held,guards_,monitors_);
        require(hud_.goal()==expected,"M31c wrong objective");
    };
    checkGoal("A-Lamp-313",false,false,false,Goal::Enter);
    checkGoal("C",false,false,false,Goal::Workshop);
    checkGoal("D/F",false,false,false,Goal::Workshop);
    checkGoal("F",false,false,false,Goal::Console);
    checkGoal("F",true,true,false,Goal::Lifting);
    checkGoal("F",true,false,false,Goal::Gallery);
    checkGoal("G-West-21",true,false,false,Goal::Collection);
    checkGoal("H",true,false,false,Goal::Take);
    checkGoal("H",true,false,true,Goal::Loading);
    checkGoal("I",true,false,true,Goal::Exit);
    advance(fixedStep,reset);
    require(hud_.goal()==Goal::Enter,"M31c objective not reset");

    const auto place = [&](Vec3 feet, float yaw) {
        player_.spawn(feet,yaw);
        camera_.face(yaw);
        world_.updateRegion(feet);
        playerExposure_ = {};
        advance(fixedStep,{});
    };
    InputActions use;
    use.interact = true;
    place({29.8f,0,-42.5f},-1.5707963f);
    require(caseSwitchInReach() && hud_.goal()==Goal::Console,"M31c console goal");
    for (int i=0;i<48;++i) advance(fixedStep,{});
    settings_.hudScale = 130;
    capture("hud-console.bmp",960,540);
    settings_.hudScale = 100;
    advance(fixedStep,use);
    require(hud_.goal()==Goal::Lifting,"M31c console action");
    for (int i=0;i<90;++i) advance(fixedStep,{});
    require(hud_.goal()==Goal::Gallery,"M31c lift complete");
    capture("hud-check.bmp",1280,720);
    place({22.75f,0,-42.5f},1.5707963f);
    require(canCollectExhibit() && hud_.goal()==Goal::Take,"M31c exhibit goal");
    advance(fixedStep,use);
    require(session_.carrying() && hud_.goal()==Goal::Loading,"M31c collection");
    place({24.5f,0,-47.6f},-1.5707963f);
    for (int i=0;i<49;++i) advance(fixedStep,{});
    require(session_.playing() && hud_.goal()==Goal::Exit,"M31c loading goal");
    capture("hud-exit.bmp",1280,720);
    advance(fixedStep,reset);

    // Use the real courtyard collision and perception code. Control the light
    // separately to distinguish a full moon from an active line of sight.
    const auto body = playerTransform();
    const auto p = body.center;
    SceneLights lights{};
    lights[0].enabled = lights[0].directional = true;
    lights[0].direction = {0,-1,0};
    lights[0].range = 12;
    lights[0].intensity = 1;
    const float bright = sampleCpuExposure(lights,collision_,body).total();
    require(bright > .99f,"M31c bright fixture blocked");
    const auto fixture = [&](const char* file, float exposure) {
        drawFrame(1280,720);
        hud_.draw(canvas_,1280,720,100,exposure,{},false);
        std::vector<unsigned char> pixels(1280*720*4);
        glReadPixels(0,0,1280,720,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        if (file) saveFrame(file,1280,720,pixels);
        return pixels;
    };
    hud_.step(.02f,"A",false,false,false,guards_,monitors_);
    require(!hud_.watched() && hud_.alert()==0 && !hud_.feedback(settings_).z,"M31c false alarm");
    const auto full = fixture("hud-bright.bmp",bright);
    lights[0].enabled = false;
    const float dark = sampleCpuExposure(lights,collision_,body).total();
    const auto empty = fixture(nullptr,dark);
    const auto center = (66*1280+62)*4;
    require(dark==0 && full[center+2]>empty[center+2]+120,"M31c moon fill");
    auto route = world_.definition().guards.front();
    route.waypoints = {{p.x+1.2f,0,p.z+.9f}};
    route.initialYaw = std::atan2(-1.2f,-.9f);
    guards_.front() = GuardAI(route);
    const auto tick = [&]() {
        guards_.front().step(float(fixedStep),body,dark,collision_,true);
        hud_.step(float(fixedStep),"A",false,false,false,guards_,monitors_);
    };
    for (int i=0; i<95; ++i) tick();
    require(hud_.alert()<.40f && !hud_.feedback(settings_).z,"M31c early vignette");
    for (int i=95; i<120; ++i) tick();
    const auto early = hud_.feedback(settings_);
    require(early.z>0 && !early.x && !early.y,"M31c missing warning at 50%");
    fixture("hud-alert50.bmp",dark);
    for (int i=120; i<156; ++i) tick();
    const auto mild = hud_.feedback(settings_);
    require(mild.z>early.z && !mild.x && !mild.y,"M31c missing early warning");
    const auto low = fixture("hud-alert65.bmp",dark);
    for (int i=156; i<190; ++i) tick();
    const auto both = hud_.feedback(settings_);
    require(hud_.watched() && hud_.alert()>.78f && both.z>0 && std::hypot(both.x,both.y)>0,
            "M31c dark close-range danger");
    const auto danger = fixture("hud-danger.bmp",dark);
    settings_.vignette = false;
    const auto shake = hud_.feedback(settings_);
    require(!shake.z && shake.x==both.x && shake.y==both.y,"M31c vignette toggle");
    const auto noRed = fixture(nullptr,dark);
    require(danger[2]>noRed[2]+20,"M31c vignette not rendered");
    settings_.shake = false;
    const auto still = fixture("hud-icons.bmp",dark);
    require(noRed!=still && hud_.watched() && hud_.alert()>.78f,"M31c shake or indicator missing");
    settings_.vignette = true;
    const auto onlyRed = hud_.feedback(settings_);
    require(!onlyRed.x && !onlyRed.y && onlyRed.z==both.z,"M31c shake toggle");
    settings_.shake = true;
    hud_.step(1.f,"A",false,false,false,guards_,monitors_);
    const auto held = hud_.feedback(settings_);
    require(held.z==both.z && held.z>mild.z && !held.x && !held.y,"M31c sustained alert");
    for (int i=190; i<228; ++i) tick();
    const auto high = fixture("hud-alert95.bmp",dark);
    require(hud_.feedback(settings_).z>held.z && high[2]>danger[2] && danger[2]>low[2],
            "M31c vignette strength did not rise");
    auto hidden = body;
    hidden.center.x -= 5;
    float previous = hud_.feedback(settings_).z;
    while (hud_.alert()>.40f) {
        guards_.front().step(float(fixedStep),hidden,dark,collision_,true);
        hud_.step(float(fixedStep),"A",false,false,false,guards_,monitors_);
        const float current = hud_.feedback(settings_).z;
        require(!hud_.watched() && current<previous && (current>0)==(hud_.alert()>.40f),
                "M31c vignette lost sync with falling alert");
        previous = current;
    }
    hud_.step(.5f,"A",false,false,false,{},{});
    const auto clear = hud_.feedback(settings_);
    require(!clear.x && !clear.y && !clear.z && !hud_.watched(),"M31c feedback did not fade");
    std::vector<Monitor> cameras;
    cameras.emplace_back(MonitorDefinition{200,{p.x,p.y+2,p.z},{0,-1,0},.5f,6,true});
    cameras.front().step(.52f,body,collision_);
    hud_.step(.01f,"D",false,false,false,guards_,cameras);
    require(hud_.alert()==cameras.front().alert() && hud_.alert()>guards_.front().alert(),
            "M31c highest monitor alert ignored");
    hud_.step(.01f,"D",false,false,false,{},cameras);
    require(hud_.watched(),"M31c camera lost observer icon");
    const auto monitorTint = hud_.feedback(settings_).z;
    cameras.front().suspend(3);
    cameras.front().step(.2f,body,collision_);
    hud_.step(.01f,"D",false,false,false,{},cameras);
    require(!hud_.watched() && hud_.alert()>0,"M31c stale observation during decay");
    require(hud_.feedback(settings_).z>0 && hud_.feedback(settings_).z<monitorTint,
            "M31c offline monitor vignette");
    require(!glGetError(),"M31c final GL error");
}

void Application::verifyMilestone31d() {
    using Icon = WorldHud::Icon;
    const auto require = [](bool ok, const char* error) {
        if (!ok) throw std::runtime_error(error);
    };
    const auto find = [&](Icon icon) -> const WorldHud::Item* {
        for (const auto& entry : worldHud_.items()) if (entry.icon==icon) return &entry;
        return nullptr;
    };
    const auto window = window_.handle();
    glfwSetWindowAttrib(window,GLFW_DECORATED,GLFW_FALSE);
    const auto capture = [&](const char* name, int w=1280, int h=720) {
        glfwSetWindowSize(window,w,h);
        glfwPollEvents();
        int width,height;
        glfwGetFramebufferSize(window,&width,&height);
        require(width==w && height==h,"M31d framebuffer size");
        drawScreen(w,h);
        if (name) {
            std::vector<unsigned char> pixels(w*h*4);
            glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
            saveFrame(name,w,h,pixels);
        }
        require(!glGetError(),"M31d GL error");
    };
    InputActions enter,use,reset,bell,overhead,first,guard;
    enter.confirm = use.interact = reset.resetScene = bell.throwDecoy = true;
    overhead.toggleFixedCamera = first.togglePerspective = guard.guardView = true;
    const auto wait = [&](int count) {
        for (int i=0; i<count; ++i) advance(fixedStep,{});
    };
    const auto place = [&](Vec3 feet, float yaw) {
        player_.spawn(feet,yaw);
        camera_ = {};
        camera_.face(yaw);
        world_.updateRegion(feet);
        playerExposure_ = {};
        wait(1);
    };
    advance(fixedStep,enter);
    advance(fixedStep,enter);
    advance(fixedStep,enter); // Skip camera sequence.
    wait(1);
    capture(nullptr);
    require(worldHud_.items().empty(),"M31d patrol should have no markers");

    place({35.5f,0,-15.1f},0);
    wait(12);
    capture("world-switch.bmp");
    require(find(Icon::Use) && find(Icon::Use)->label==menuText::hud[3],"M31d shutdown action");
    advance(fixedStep,use);
    capture(nullptr);
    require(find(Icon::Use) && find(Icon::Use)->value>0,"M31d missing key press");
    wait(9);
    capture("world-offline.bmp");
    require(find(Icon::Done) && find(Icon::Timer) && find(Icon::Timer)->seconds==6,
            "M31d shutdown confirmation or timer");
    wait(102);
    capture("world-timer.bmp");
    require(!find(Icon::Done) && !find(Icon::Use) && find(Icon::Timer) &&
            std::abs(find(Icon::Timer)->value-monitors_[0].remaining()/6)<.0001f,"M31d timer mismatch");
    wait(252);
    capture(nullptr);
    require(monitors_[0].active() && !find(Icon::Timer) && find(Icon::Use),"M31d timer expiry");
    advance(fixedStep,use);
    advance(fixedStep,reset);
    capture(nullptr);
    require(!find(Icon::Timer) && !find(Icon::Done),"M31d reset stale feedback");

    place({29.8f,0,-42.5f},-1.5707963f);
    capture("world-console.bmp",960,540);
    require(find(Icon::Use) && find(Icon::Use)->label==menuText::actions[1],"M31d lift action");
    advance(fixedStep,use);
    wait(36);
    capture("world-lift.bmp",1920,1080);
    require(find(Icon::Lift) && find(Icon::Lift)->value==caseLiftProgress_,"M31d animation progress");
    wait(40);
    capture(nullptr);
    require(!find(Icon::Lift) && !find(Icon::Use),"M31d stale lift");
    place({22.75f,0,-42.5f},1.5707963f);
    wait(12);
    capture("world-take.bmp");
    require(find(Icon::Use) && find(Icon::Use)->label==menuText::actions[2],"M31d collection");
    advance(fixedStep,use);
    wait(10);
    capture(nullptr);
    require(session_.carrying() && find(Icon::Done),"M31d pickup feedback");

    place({28,0,-52.25f},3.1415926f);
    wait(12);
    capture("world-grab.bmp");
    require(find(Icon::Use) && find(Icon::Use)->label==menuText::actions[0],"M31d grab");
    advance(fixedStep,use);
    wait(28);
    capture("world-drag.bmp");
    require(find(Icon::Use) && find(Icon::Use)->drag && grab_.held(),"M31d drag direction");
    advance(fixedStep,overhead);
    capture("world-top.bmp");
    require(find(Icon::Use) && find(Icon::Use)->drag,"M31d overhead cutaway");
    advance(fixedStep,guard);
    capture(nullptr);
    require(!find(Icon::Use),"M31d guard view has player input");
    advance(fixedStep,first);
    capture("world-first.bmp");
    require(find(Icon::Use) && find(Icon::Use)->drag,"M31d first person");
    advance(fixedStep,use);
    place({24.5f,0,-47.6f},0);
    capture(nullptr);
    require(!find(Icon::Use) && !find(Icon::Done),"M31d stale after moving away");

    advance(fixedStep,reset);
    const Vec3 aimFeet{35.25f,0,-30.6f};
    place(aimFeet,0);
    const auto& lights = world_.regionalLights();
    const auto light = std::find_if(lights.begin(),lights.end(),
        [](const auto& entry) { return entry.breakableFixture.has_value(); });
    require(light!=lights.end(),"M31d missing lamp");
    const auto target = world_.transform(*light->breakableFixture).center;
    const float dx = target.x-aimFeet.x, dz = target.z-aimFeet.z;
    const auto bulb = *light->breakableFixture;
    const float lampYaw = std::atan2(dx,-dz);
    camera_.face(lampYaw+.13f);
    wait(15);
    capture("world-assist.bmp",1920,1080);
    require(aimedLamp() && find(Icon::Lock) && find(Icon::Aim),"M31d third person lamp lock");
    const auto lockedView = currentView(playerTransform());
    const auto screen = lockedView.project(target,1280,720);
    require(std::abs(find(Icon::Lock)->x-screen.x)<.01f && std::abs(find(Icon::Lock)->y-screen.y)<.01f,
            "M31d diamond not on lamp");
    camera_.face(lampYaw+.9f);
    require(!aimedLamp(),"M31d assisted throw outside cone");
    camera_.face(lampYaw);
    camera_.orbit(0,190);
    require(!aimedLamp(),"M31d offscreen lamp locked");
    camera_.orbit(0,-190);
    advance(fixedStep,overhead);
    require(!aimedLamp(),"M31d overhead lamp lock");
    advance(fixedStep,overhead);
    advance(fixedStep,guard);
    require(!aimedLamp(),"M31d guard lamp lock");
    advance(fixedStep,reset);
    place({35.25f,0,-33.4f},lampYaw);
    require(!assistedLamp(lockedView,nullptr),"M31d assisted throw beyond reach");

    place(aimFeet,lampYaw);
    const auto original = world_.transform(ObjectId::Crate);
    world_.setTransform(ObjectId::Crate,{{35.125f,2.43f,-28.875f},{.32f,.10f,.08f}});
    require(!collision_.castSegment(lockedView.eye,target,CollisionMask::Sight) &&
            !assistedLamp(lockedView,nullptr),"M31d blocked arc locked");
    world_.setTransform(ObjectId::Crate,{{35.125f,2.8f,-28.875f},{1,.15f,.08f}});
    require(collision_.castSegment(lockedView.eye,target,CollisionMask::Sight).has_value() &&
            !assistedLamp(lockedView,nullptr),"M31d occluded lamp locked");
    world_.setTransform(ObjectId::Crate,original);
    camera_.face(lampYaw+.13f);
    require(aimedLamp().has_value(),"M31d no lock after obstruction cleared");
    advance(fixedStep,bell);
    require(noises_.flying() && !aimedLamp() && world_.breakableLampTarget(bulb),
            "M31d lamp broke before impact or stale lock");
    for (int i=0;i<70 && noises_.flying();++i) wait(1);
    capture("world-assist-hit.bmp");
    require(!noises_.flying() && !world_.breakableLampTarget(bulb) && !find(Icon::Lock) &&
            !find(Icon::Aim),"M31d assisted throw missed or stale prompt");
    advance(fixedStep,reset);
    place(aimFeet,lampYaw);
    require(aimedLamp().has_value(),"M31d reset did not restore lamp");
    auto aim = first;
    aim.lookY = (-std::atan2(target.y-1.3f,std::hypot(dx,dz))-.22f)/.003f;
    advance(fixedStep,aim);
    capture("world-aim.bmp");
    require(aimedLamp() && find(Icon::Aim),"M31d work lamp prompt");
    advance(fixedStep,reset);
    place({5,0,-3.55f},std::atan2(-1.65f,3.85f));
    capture("world-bell.bmp");
    require(find(Icon::Aim) && find(Icon::Aim)->label==menuText::actions[4],"M31d rail prompt");
    advance(fixedStep,bell);
    wait(58);
    capture("world-turn.bmp");
    require(!find(Icon::Aim),"M31d throw hint obscures investigation");
    camera_.face(.47f);
    capture("world-investigate.bmp");
    require(guards_[3].investigatingDecoy() && find(Icon::Question),"M31d investigation icon");
    advance(fixedStep,reset);
    place({9.8f,0,-9.95f},0);
    wait(8);
    capture("world-eye.bmp");
    require(guards_[3].seesPlayer() && find(Icon::Eye),"M31d watch icon");
    advance(fixedStep,first);
    camera_.face(2.5f);
    capture("world-edge.bmp");
    require(find(Icon::Edge),"M31d edge threat");
    advance(fixedStep,first);
    camera_.face(0);
    for (int i=0; i<220 && guards_[3].alert()<.8f; ++i) wait(1);
    capture("world-danger.bmp",2560,1440);
    require(find(Icon::Danger) && find(Icon::Danger)->value==guards_[3].alert(),"M31d high alert");

    // Exercise visibility and placement with exact camera-space positions.
    SceneBoxes boxes;
    CollisionWorld collision(boxes);
    CameraView view{{0,1,0},{1,0,0},{0,1,0},{0,0,-1}};
    const auto begin = [&](double t) { worldHud_.begin(1280,720,100,view,{},t,false,false); };
    begin(0);
    worldHud_.threat(collision,1,{0,2,-16},true,false,.4f);
    require(find(Icon::Eye),"M31d far guard");
    const float farRadius = find(Icon::Eye)->halfWidth;
    begin(0);
    worldHud_.threat(collision,1,{0,2,-5},true,false,.4f);
    require(find(Icon::Eye) && find(Icon::Eye)->halfWidth>farRadius,"M31d guard distance scaling");
    worldHud_.threat(collision,2,{0,2,-5},true,false,.9f);
    require(find(Icon::Eye) && find(Icon::Danger) &&
            std::abs(find(Icon::Eye)->y-find(Icon::Danger)->y)>52,"M31d overlapping markers");
    boxes.push_back({ObjectId::ThinWall,{{0,1,-2},{1,2,.1f}},1});
    begin(0);
    worldHud_.threat(collision,1,{0,2,-5},true,false,.4f);
    worldHud_.prompt(collision,{0,1,-5},ObjectId::Crate,Icon::Use,L"E",0,false);
    worldHud_.timer(collision,{0,1,-5},4,6);
    require(worldHud_.items().empty(),"M31d wall penetration");
    boxes.clear();
    for (float side : {-1.f,1.f}) {
        begin(0);
        worldHud_.threat(collision,3,{side*6,1,-1},false,true,0);
        require(!find(Icon::Edge),"M31d harmless offscreen investigation");
        worldHud_.threat(collision,3,{side*6,1,-1},true,false,.4f);
        require(find(Icon::Edge) && (find(Icon::Edge)->x-640)*side>550 &&
                std::cos(find(Icon::Edge)->angle)*side>0,"M31d edge direction");
        begin(.12);
        worldHud_.threat(collision,3,{side*6,1,-1},false,false,.3f);
        require(find(Icon::Edge) && std::abs(find(Icon::Edge)->alpha-.5f)<.01f,"M31d edge fade");
        begin(.3);
        worldHud_.threat(collision,3,{side*6,1,-1},false,false,.2f);
        require(!find(Icon::Edge),"M31d stale threat");
    }
}

void Application::verifyMilestone31e() {
    const auto require = [](bool ok, const char* message) {
        if (!ok) throw std::runtime_error(message);
    };
    const auto exit = world_.definition().exit;
    const DetectionSource guard{DetectionKind::Guard,103};
    const auto grade = [&](int failures, int alerts, double seconds) {
        GameSession run(false);
        for (int i=0; i<failures; ++i) {
            run.step(1,exit.center,exit,3,guard);
            run.step(1,exit.center,exit,3,guard);
            require(run.detections()==i+1 && run.elapsed()==1,"M31e duplicate failure");
            run.restart();
        }
        run.collect();
        run.step(seconds,exit.center,exit,alerts,{});
        run.step(1,exit.center,exit,1,guard);
        require(run.state()==SessionState::Escaped && run.detections()==failures &&
                run.alerts()==alerts && run.elapsed()==seconds,"M31e result not frozen");
        return run.rank();
    };
    require(grade(0,0,180)=='S' && grade(0,0,180+fixedStep)=='A' && grade(0,1,1)=='A' &&
            grade(0,3,181)=='A' && grade(0,4,1)=='B' && grade(1,0,1)=='B' &&
            grade(2,0,1)=='B' && grade(3,0,1)=='C',"M31e rank boundaries");

    auto window = window_.handle();
    glfwSetWindowAttrib(window,GLFW_DECORATED,GLFW_FALSE);
    const auto resize = [&](int w, int h) {
        glfwSetWindowSize(window,w,h);
        glfwPollEvents();
        int width,height;
        glfwGetFramebufferSize(window,&width,&height);
        require(width==w && height==h,"M31e framebuffer size");
        drawScreen(w,h);
        require(!glGetError(),"M31e render error");
    };
    const auto capture = [&](std::string page) {
        for (int h : {720,1080,1440}) {
            const int w = h*16/9;
            resize(w,h);
            std::vector<unsigned char> pixels(w*h*4);
            glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
            saveFrame(("end-"+page+"-"+std::to_string(h)+".bmp").c_str(),w,h,pixels);
        }
    };
    InputActions enter,esc,reset,debug,quit;
    enter.confirm = esc.pause = reset.resetScene = debug.toggleDebug = quit.quit = true;
    const auto wait = [&](int ticks) {
        for (int i=0; i<ticks; ++i) advance(fixedStep,{});
    };
    const auto place = [&](Vec3 feet) {
        player_.spawn(feet,0);
        camera_ = {};
        camera_.face(0);
        world_.updateRegion(feet);
        playerExposure_ = {};
        wait(1);
    };
    const auto click = [&](int row,int w,int h) {
        resize(w,h);
        InputActions mouse;
        mouse.aspect = float(w)/h;
        mouse.pointerX = .5f;
        const float height = std::max(1080.f,810.f/mouse.aspect);
        mouse.pointerY = .5f+(653+row*107-540)/height;
        mouse.click = mouse.mouseDown = true;
        advance(fixedStep,mouse);
        require(session_.finished(),"M31e premature click");
        mouse.click = mouse.mouseDown = false;
        advance(fixedStep,mouse);
    };
    wait(30);
    capture("title");
    advance(fixedStep,enter);
    wait(60);
    capture("briefing");
    advance(fixedStep,enter);
    advance(fixedStep,enter); // Skip camera sequence.
    wait(45);
    capture("play");
    const double time = session_.elapsed();
    advance(fixedStep,esc);
    wait(10);
    capture("pause");
    advance(fixedStep,esc);
    require(session_.playing() && session_.elapsed()==time,"M31e pause");
    place({35.5f,0,-15.1f});
    wait(12);
    capture("interaction");
    for (int scale : {80,100,130}) {
        settings_.hudScale = scale;
        for (int i=0; i<=8; ++i) {
            resize(800+100*i,800-20*i);
            require(!worldHud_.items().empty(),"M31e resize lost prompt");
        }
    }
    settings_.hudScale = 100;
    // Project two watchers and an interaction onto the same part of the screen.
    SceneBoxes boxes;
    CollisionWorld empty(boxes);
    CameraView view{{0,1,0},{1,0,0},{0,1,0},{0,0,-1}};
    for (int scale : {80,100,130}) {
        worldHud_.begin(1280,720,scale,view,{},0,false,false);
        const Vec3 anchor{1,1.4f,-5};
        worldHud_.threat(empty,1,anchor,true,false,.4f);
        worldHud_.threat(empty,2,anchor,true,false,.9f,true);
        worldHud_.prompt(empty,anchor,{},WorldHud::Icon::Use,menuText::hud[3],0,false);
        const auto& items = worldHud_.items();
        require(items.size()==3,"M31e lost stacked marker");
        for (std::size_t i=0; i<items.size(); ++i) {
            for (std::size_t j=0; j<i; ++j) {
                const auto& a = items[i];
                const auto& b = items[j];
                require(std::abs(a.x-b.x)>=a.halfWidth+b.halfWidth ||
                        std::abs(a.y-b.y)>=a.halfHeight+b.halfHeight,"M31e marker overlap");
            }
        }
    }
    // Opt in on a desktop to avoid switching monitors on unattended test runs.
    if (GetEnvironmentVariableW(L"UMBRA_TEST_FULLSCREEN",nullptr,0)) {
        mode_ = RunMode::Interactive;
        for (bool full : {true,false}) {
            settings_.fullscreen = full;
            applySettings();
            glfwPollEvents();
            require(bool(glfwGetWindowMonitor(window))==full,"M31e fullscreen toggle");
            int w,h;
            glfwGetFramebufferSize(window,&w,&h);
            drawScreen(w,h);
            require(!glGetError(),"M31e fullscreen rendering");
        }
        mode_ = RunMode::Milestone31eTest;
    }
    advance(fixedStep,reset);
    place({9.8f,0,-9.95f});
    for (int i=0; i<220 && guards_[3].alert()<.8f; ++i) wait(1);
    require(session_.alerts()==1 && session_.playing(),"M31e alert crossing");
    capture("danger");
    wait(120);
    require(session_.detectedBy() && TitleMenu::detectorName(*session_.detectedBy())==L"庭院岗亭守卫" &&
            session_.detections()==1 && shouldQuit(quit),"M31e guard result");
    capture("failure");
    click(0,1280,720);
    require(session_.playing() && session_.detections()==1 && !session_.alerts() &&
            !session_.elapsed(),"M31e retry");
    advance(fixedStep,reset);
    require(session_.detections()==1,"M31e voluntary reset");
    const auto monitorRun = [&](bool debugEnabled) {
        place({35.5f,0,-19.f});
        advance(fixedStep,showDebug_ != debugEnabled ? debug : InputActions{});
        require(showDebug_==debugEnabled,"M31e debug toggle");
        resize(1280,720);
        wait(150);
        require(session_.detectedBy() && TitleMenu::detectorName(*session_.detectedBy())==L"安保门廊监控"
                && session_.alerts()==1,"M31e monitor result");
        return session_.elapsed();
    };
    const double withDebug = monitorRun(true);
    capture("monitor");
    advance(fixedStep,reset);
    require(session_.detections()==2,"M31e R after failure");
    require(monitorRun(false)==withDebug && session_.detections()==3,"M31e F1 gameplay drift");
    advance(fixedStep,esc);
    require(session_.state()==SessionState::Title && !session_.detections(),"M31e return home");
    advance(fixedStep,enter);
    advance(fixedStep,enter);
    advance(fixedStep,enter); // Skip camera sequence.
    const auto finish = [&]() {
        session_.step(137.0,playerTransform().center,exit,0,{});
        session_.collect();
        place({exit.center.x,0,exit.center.z});
        wait(20);
        advance(fixedStep,enter); // Skip camera sequence.
        require(session_.state()==SessionState::Escaped && shouldQuit(quit),"M31e extraction");
    };
    finish();
    require(session_.rank()=='S',"M31e new task stats");
    capture("success");
    advance(fixedStep,enter);
    require(session_.playing() && !session_.carrying() && !session_.elapsed(),"M31e replay");
    session_.step(1,exit.center,exit,1,guard);
    advance(fixedStep,enter);
    finish();
    require(session_.rank()=='B',"M31e retained failure");
    click(0,1920,1080);
    require(session_.playing() && !session_.detections(),"M31e replay count");
    finish();
    click(1,800,1200);
    require(session_.state()==SessionState::Title,"M31e portrait click");
    advance(fixedStep,enter);
    advance(fixedStep,enter);
    advance(fixedStep,enter); // Skip camera sequence.
    session_.step(1,exit.center,exit,1,guard);
    click(2,2560,1440);
    require(glfwWindowShouldClose(window),"M31e quit");
}

void Application::verifyMilestone32a() {
    const auto require = [](bool ok, const char* error) {
        if (!ok) throw std::runtime_error(error);
    };
    constexpr int w = 1920, h = 1080;
    auto window = window_.handle();
    glfwSetWindowAttrib(window,GLFW_DECORATED,GLFW_FALSE);
    glfwSetWindowSize(window,w,h);
    glfwPollEvents();
    int width,height;
    glfwGetFramebufferSize(window,&width,&height);
    require(width==w && height==h,"M32a framebuffer");
    const auto read = [&](const char* file) {
        std::vector<unsigned char> image(w*h*4);
        glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,image.data());
        if (file) saveFrame(file,w,h,image);
        require(!glGetError(),"M32a GL error");
        return image;
    };
    InputActions enter,down,esc,reset;
    enter.confirm = esc.pause = reset.resetScene = true;
    down.menuStep = 1;
    const auto select = [&](int n) {
        for (int i=0; i<n; ++i) advance(fixedStep,down);
        advance(fixedStep,enter);
    };
    settingsFile_ = std::filesystem::current_path()/"m32a-test"/"settings.json";
    select(1);
    drawScreen(w,h);
    read("fx-settings.bmp");
    select(11);
    drawScreen(w,h);
    read("fx-menu.bmp");
    for (int i=0; i<5; ++i) select(i ? 1 : 0);
    const auto saved = Settings::load(settingsFile_).environment;
    require(!titleMenu_.saveFailed && !saved.moths && !saved.fireflies && !saved.dust &&
            !saved.leaves && !saved.fountain,"M32a settings persistence");
    select(int(menuText::environmentItems.size())-5);
    advance(fixedStep,esc);
    require(titleMenu_.home(),"M32a nested back");
    InputActions up;
    up.menuStep = -1;
    advance(fixedStep,up);
    select(0);
    select(0);
    advance(fixedStep,enter); // Skip camera sequence.
    require(session_.playing(),"M32a start");
    EnvironmentOptions off{false,false,false,false,false,false,false,false,false,false,false};
    auto& fx = settings_.environment;
    struct Shot {
        const char* name;
        Vec3 feet;
        float yaw, pitch;
        bool EnvironmentOptions::*flag;
    };
    const Shot shots[]{
        {"moths",{-26.9f,0,-4.3f},0,-.25f,&EnvironmentOptions::moths},
        {"dust",{-20.1f,0,-3.12f},0,.11f,&EnvironmentOptions::dust},
        {"leaves",{-29.2f,0,-4.25f},1.57f,.04f,&EnvironmentOptions::leaves},
        {"garden",{8.1f,0,-17.9f},-1.12f,.10f,&EnvironmentOptions::fireflies},
        {"fountain",{-24.1f,0,-3.75f},3.14159f,.26f,&EnvironmentOptions::fountain}
    };
    const auto place = [&](const Shot& shot) {
        player_.spawn(shot.feet,shot.yaw);
        world_.updateRegion(shot.feet);
        camera_ = {};
        camera_.togglePerspective();
        camera_.face(shot.yaw);
        camera_.orbit(0,(shot.pitch-.22f)/.003f);
        playerExposure_ = {};
    };
    const auto changed = [](const auto& a, const auto& b) {
        int n = 0;
        for (std::size_t i=0; i<a.size(); i+=4)
            if (std::abs(int(a[i+1])-b[i+1])>4) ++n;
        return n;
    };
    for (const auto& shot : shots) {
        place(shot);
        fx = off;
        drawFrame(w,h);
        drawFrame(w,h);
        const auto before = read(nullptr);
        fx.*shot.flag = true;
        drawFrame(w,h);
        const auto enabled = read(nullptr);
        fx = off;
        drawFrame(w,h);
        const auto restored = read(nullptr);
        std::printf("%s: %d pixels, residual %d\n",shot.name,changed(before,enabled),changed(before,restored));
        require(changed(before,enabled)>30 && before==restored,"M32a toggle or stale frame");
        session_.step(.55,shot.feet,world_.definition().exit,0,{});
        drawFrame(w,h);
        const auto later = read(nullptr);
        fx.*shot.flag = true;
        drawFrame(w,h);
        const auto moving = read(nullptr);
        int motion = 0;
        for (std::size_t i=1; i<before.size(); i+=4) {
            const int delta = int(moving[i])-later[i] - (int(enabled[i])-before[i]);
            motion += std::abs(delta)>4;
        }
        require(motion>30,"M32a stationary particles");
        session_.restart();
        fx = {};
        drawFrame(w,h);
        const auto all = read(("fx-"+std::string(shot.name)+".bmp").c_str());
        advance(fixedStep,esc);
        advance(.1,{});
        drawFrame(w,h);
        require(all==read(nullptr),"M32a paused drift");
        advance(fixedStep,esc);
    }
    const Shot workshop{"workshop",{35.25f,0,-30.6f},-3.07f,-.50f,&EnvironmentOptions::moths};
    place(workshop);
    const auto& lights = world_.regionalLights();
    const auto lamp = std::find_if(lights.begin(),lights.end(),[](const SceneLight& l) {
        return l.breakableFixture.has_value();
    });
    require(lamp!=lights.end(),"M32a work light");
    const auto compareMoths = [&]() {
        fx = off;
        drawFrame(w,h);
        const auto before = read(nullptr);
        fx.moths = true;
        drawFrame(w,h);
        return changed(before,read(nullptr));
    };
    require(compareMoths()>30,"M32a missing work lamp moths");
    require(world_.breakLight(*lamp->breakableFixture) && compareMoths()==0,"M32a moths at broken light");
    advance(fixedStep,reset);
    place(workshop);
    require(compareMoths()>30,"M32a restart did not restore moths");
    fx = {};
    const auto& pool = shots[4];
    for (int i=0; i<16; ++i) {
        const float angle = i*6.2831853f/16;
        auto shot = pool;
        shot.feet = {-24.1f-1.44f*std::sin(angle),0,-1.4f+1.44f*std::cos(angle)};
        shot.yaw = angle;
        shot.pitch = .49f;
        place(shot);
        drawFrame(w,h);
        read(i%4 ? nullptr : ("fx-rim-"+std::to_string(i)+".bmp").c_str());
    }
    place(pool);
    drawFrame(w,h);
    const auto first = read(nullptr);
    for (int i=0; i<35; ++i) advance(fixedStep,{});
    drawFrame(w,h);
    require(changed(first,read(nullptr))>100,"M32a frozen water");
    advance(fixedStep,reset);
    place(pool);
    drawFrame(w,h);
    require(first==read(nullptr),"M32a reset");
    if (!GetEnvironmentVariableW(L"UMBRA_TEST_FX_BENCH",nullptr,0)) return;
    std::ofstream csv("fx-timings.csv");
    csv << "shot,round,mode,frame_ms\n";
    for (const auto& shot : shots) {
        place(shot);
        for (int round=0; round<3; ++round) {
            for (int j=0; j<3; ++j) {
                const int mode = (round+j)%3;
                fx = mode==2 ? EnvironmentOptions{} : off;
                if (mode==1) fx.*shot.flag = true;
                for (int i=-15; i<120; ++i) {
                    session_.step(fixedStep,shot.feet,world_.definition().exit,0,{});
                    const double start = glfwGetTime();
                    drawFrame(w,h);
                    glFinish();
                    if (i>=0) csv << shot.name << ',' << round << ',' << mode << ','
                                  << (glfwGetTime()-start)*1000 << '\n';
                }
                session_.restart();
            }
        }
    }
}

void Application::verifyMilestone32b() {
    const auto require = [](bool ok, const char* error) {
        if (!ok) throw std::runtime_error(error);
    };
    constexpr int w = 1920, h = 1080;
    auto window = window_.handle();
    glfwSetWindowAttrib(window,GLFW_DECORATED,GLFW_FALSE);
    glfwSetWindowSize(window,w,h);
    glfwPollEvents();
    int width,height;
    glfwGetFramebufferSize(window,&width,&height);
    require(width==w && height==h,"M32b framebuffer");
    const auto capture = [&](const char* name = nullptr, bool screen = false) {
        if (screen) drawScreen(w,h);
        else drawFrame(w,h);
        std::vector<unsigned char> pixels(w*h*4);
        glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        if (name) saveFrame(name,w,h,pixels);
        require(!glGetError(),"M32b GL error");
        return pixels;
    };
    const auto changed = [](const auto& a,const auto& b) {
        int n = 0;
        for (std::size_t i=1; i<a.size(); i+=4)
            if (std::abs(int(a[i])-b[i])>4) ++n;
        return n;
    };
    InputActions enter,down,esc,reset,use,bell,west,east;
    enter.confirm = esc.pause = reset.resetScene = use.interact = bell.throwDecoy = true;
    down.menuStep = 1;
    west.strafe = 1;
    east.strafe = -1;
    const auto wait = [&](int n, InputActions action = {}) {
        for (int i=0; i<n; ++i) advance(fixedStep,action);
    };
    const auto place = [&](Vec3 feet, float yaw) {
        player_.spawn(feet,yaw);
        camera_ = {};
        camera_.face(yaw);
        world_.updateRegion(feet);
        playerExposure_ = {};
    };
    auto& fx = settings_.environment;
    settingsFile_ = std::filesystem::current_path()/"m32b-test"/"settings.json";
    wait(2,enter);
    advance(fixedStep,enter); // Skip camera sequence.
    wait(1,esc);
    wait(2,down);
    wait(1,enter);
    wait(11,down);
    wait(1,enter);
    wait(15);
    capture("wind-settings.bmp",true);
    wait(5,down);
    for (int i=0; i<3; ++i) {
        if (i) wait(1,down);
        wait(1,enter);
    }
    const auto saved = Settings::load(settingsFile_).environment;
    require(!titleMenu_.saveFailed && !saved.wind && !saved.scatter && !saved.dragDust &&
            saved.moths && saved.leaves,"M32b independent settings");
    wait(3,esc);
    require(session_.playing(),"M32b nested pause resume");

    // The danger vignette is intentionally hidden by pause. Isolate world animation here.
    settings_.vignette = settings_.shake = false;
    const bool measure = GetEnvironmentVariableW(L"UMBRA_TEST_WIND_BENCH",nullptr,0)!=0;
    std::ofstream csv;
    if (measure) {
        csv.open("wind-timings.csv");
        csv << "effect,round,enabled,ms\n";
    }
    const auto compare = [&](const char* label, bool& flag, const char* file, int minimum) {
        flag = false;
        const auto before = capture();
        flag = true;
        const auto on = capture(file);
        flag = false;
        const auto off = capture();
        std::printf("%s: %d changed pixels\n",label,changed(before,on));
        require(changed(before,on)>minimum && before==off,"M32b toggle or residual");
        flag = true;
        wait(1,esc);
        require(session_.state()==SessionState::Paused && on==capture(),"M32b pause entry drift");
        wait(18);
        require(on==capture(),"M32b pause drift");
        wait(1,esc);
        if (!measure) return;
        for (int r=0; r<3; ++r) {
            for (int i=0; i<2; ++i) {
                flag = (r+i)%2;
                for (int n=-16; n<120; ++n) {
                    const double start = glfwGetTime();
                    drawFrame(w,h);
                    glFinish();
                    const double ms = (glfwGetTime()-start)*1000;
                    if (n>=0) csv << label << ',' << r << ',' << flag << ',' << ms << '\n';
                }
            }
        }
        flag = true;
    };
    // Keep the simulation and first-person camera stationary to isolate deformation.
    fx = {false,false,false,false,false};
    place({-27.4f,0,-3.8f},-.45f);
    camera_.togglePerspective();
    camera_.orbit(0,-75);
    wait(3);
    compare("canopy",fx.wind,"wind-court.bmp",500);
    const auto first = capture();
    showShadowDepth_ = true;
    const auto depth = capture();
    showShadowDepth_ = false;
    fx.wind = false;
    const auto still = capture();
    session_.step(2,player_.position(),world_.definition().exit,0,{});
    require(still==capture(),"M32b stationary plants drifted");
    showShadowDepth_ = true;
    require(depth==capture(),"M32b changed shadow map");
    showShadowDepth_ = false;
    fx.wind = true;
    require(changed(first,capture("wind-gust.bmp"))>500,"M32b wind frozen");
    // Look along the road to see the falling leaves outside the close tree shot.
    place({-29.2f,0,-4.25f},1.57f);
    camera_.togglePerspective();
    camera_.orbit(0,-60);
    fx.leaves = true;
    const auto drifting = capture("wind-leaves.bmp");
    fx.leaves = false;
    const auto movingTrees = capture();
    fx.wind = false;
    fx.leaves = true;
    const auto calm = capture();
    fx.leaves = false;
    const auto bare = capture();
    require(changed(drifting,movingTrees)>30 && changed(calm,bare)>30,"M32b missing leaves");
    int shifted = 0;
    for (std::size_t i=1; i<calm.size(); i+=4) {
        const int delta = int(drifting[i])-movingTrees[i] - (int(calm[i])-bare[i]);
        shifted += std::abs(delta)>4;
    }
    require(shifted>30,"M32b leaves did not respond to the wind");
    place({6.9f,0,-19.65f},-2.6f);
    camera_.togglePerspective();
    compare("hedge",fx.wind,"wind-hedge.bmp",200);
    fx = {};
    wait(1,reset);
    const Vec3 feet{35.25f,0,-30.6f};
    const auto aim = [&]() {
        place(feet,std::atan2(-.25f,-3.45f));
        wait(15);
        require(aimedLamp().has_value(),"M32b missing lamp lock");
        wait(1,bell);
        require(noises_.flying() && !particles_.startled(),"M32b premature scatter");
        for (int i=0; i<70 && noises_.flying(); ++i) wait(1);
    };
    aim();
    require(particles_.startled().has_value(),"M32b impact missed");
    wait(20);
    compare("scatter",fx.scatter,"wind-scatter.bmp",30);
    wait(60);
    require(!particles_.startled(),"M32b stale moths");
    wait(1,reset);
    fx.scatter = false;
    aim();
    require(!particles_.startled(),"M32b disabled scatter");
    wait(1,reset);
    fx = {};
    place({28,0,-52.25f},3.1415926f);
    wait(12);
    wait(1,use);
    wait(25,east);
    require(grab_.held() && particles_.puffs().empty(),"M32b dust at track end");
    wait(35,west);
    require(!particles_.puffs().empty(),"M32b moving cover missing dust");
    compare("drag",fx.dragDust,"wind-drag.bmp",60);
    wait(40);
    require(particles_.puffs().empty(),"M32b dust while standing still");
    fx.dragDust = false;
    wait(10,east);
    require(particles_.puffs().empty(),"M32b dust emitted while disabled");
    fx.dragDust = true;
    wait(14,east);
    require(!particles_.puffs().empty(),"M32b reverse missing dust");
    wait(1,reset);
    require(particles_.puffs().empty() && !particles_.startled(),"M32b stale after restart");
}

void Application::verifyMilestone32c() {
    const auto require = [](bool ok, const char* error) {
        if (!ok) throw std::runtime_error(error);
    };
    constexpr int w = 1920, h = 1080;
    auto window = window_.handle();
    glfwSetWindowAttrib(window,GLFW_DECORATED,GLFW_FALSE);
    glfwSetWindowSize(window,w,h);
    glfwPollEvents();
    int width,height;
    glfwGetFramebufferSize(window,&width,&height);
    require(width==w && height==h,"M32c framebuffer");
    const auto capture = [&](std::string name = {}, bool screen = false) {
        if (screen) drawScreen(w,h);
        else drawFrame(w,h);
        std::vector<unsigned char> pixels(w*h*4);
        glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        if (!name.empty()) saveFrame(("atmos-"+name+".bmp").c_str(),w,h,pixels);
        require(!glGetError(),"M32c rendering");
        return pixels;
    };
    InputActions enter,down,esc,reset,use;
    enter.confirm = esc.pause = reset.resetScene = use.interact = true;
    down.menuStep = 1;
    const auto wait = [&](int ticks, InputActions action = {}) {
        for (int i=0; i<ticks; ++i) advance(fixedStep,action);
    };
    settingsFile_ = std::filesystem::current_path()/"m32c-test"/"settings.json";
    wait(2,enter);
    advance(fixedStep,enter); // Skip camera sequence.
    wait(1,esc);
    wait(2,down);
    wait(1,enter);
    wait(11,down);
    wait(1,enter);
    wait(8,down);
    wait(15);
    capture("menu",true);
    for (int i=0; i<3; ++i) {
        if (i) wait(1,down);
        wait(1,enter);
    }
    const auto saved = Settings::load(settingsFile_).environment;
    require(!titleMenu_.saveFailed && !saved.grading && !saved.moonDust && !saved.exhibitGlow &&
            saved.dust && saved.wind && saved.dragDust,"M32c settings");
    wait(3,esc);
    require(session_.playing(),"M32c menu resume");
    auto& fx = settings_.environment;
    fx = {};
    int doors = 0;
    for (const auto& region : world_.definition().regions) {
        if (!region.lookTransition) continue;
        ++doors;
        const auto axis = region.lookTransition->axis;
        const auto& box = region.bounds.front();
        const float radius = std::abs(axis.x)*box.halfSize.x+std::abs(axis.z)*box.halfSize.z;
        const auto sample = [&](float d) {
            world_.updateRegion({box.center.x+axis.x*d,0,box.center.z+axis.z*d});
            return world_.currentLook().value();
        };
        const auto a = sample(-radius-.01f), b = sample(radius+.01f);
        for (int i=0; i<=40; ++i) {
            const float t = 1-std::abs(i-20)/20.f;
            const float mix = t*t*(3-2*t);
            const auto look = sample(radius*(2*t-1));
            const auto check = [&](float x, float y, float z) {
                require(std::abs(x+(y-x)*mix-z)<.0001f,"M32c doorway discontinuity");
            };
            check(a.balance.x,b.balance.x,look.balance.x);
            check(a.balance.y,b.balance.y,look.balance.y);
            check(a.balance.z,b.balance.z,look.balance.z);
            check(a.contrast,b.contrast,look.contrast);
        }
    }
    require(doors==7,"M32c missing doorway");
    const auto place = [&](Vec3 feet, float yaw, float pitch = .04f) {
        player_.spawn(feet,yaw);
        camera_ = {};
        camera_.togglePerspective();
        camera_.face(yaw);
        camera_.orbit(0,(pitch-.22f)/.003f);
        world_.updateRegion(feet);
        playerExposure_ = {};
    };
    const bool bench = GetEnvironmentVariableW(L"UMBRA_TEST_GRADE_BENCH",nullptr,0)!=0;
    std::ofstream csv;
    if (bench) {
        csv.open("atmos-timings.csv");
        csv << "effect,round,enabled,ms\n";
    }
    const auto compare = [&](std::string name, bool& flag, int minimum) {
        flag = false;
        const auto off = capture(name+"-off");
        flag = true;
        const auto on = capture(name);
        int changed = 0;
        for (std::size_t i=0; i<on.size(); i+=4)
            if (std::abs(int(off[i])-on[i])>3 || std::abs(int(off[i+2])-on[i+2])>3) ++changed;
        std::printf("%s: %d changed pixels\n",name.c_str(),changed);
        if (minimum) require(changed>=minimum,"M32c missing effect");
        else require(off==on,"M32c effect outside time or location");
        flag = false;
        require(off==capture(),"M32c toggle residue");
        flag = true;
        if (!bench || !minimum) return;
        for (int r=0; r<3; ++r) {
            for (int j=0; j<2; ++j) {
                flag = (r+j)%2;
                for (int i=-16; i<120; ++i) {
                    const double start = glfwGetTime();
                    drawFrame(w,h);
                    glFinish();
                    const double ms = (glfwGetTime()-start)*1000;
                    if (i>=0) csv << name << ',' << r << ',' << flag << ',' << ms << '\n';
                }
            }
        }
        flag = true;
    };
    place({-29.2f,0,-4.25f},1.57f);
    compare("courtyard",fx.grading,10000);
    compare("outside",fx.moonDust,0);
    place({16.8f,0,-16.1f},-3.08f,-.13f);
    compare("foyer",fx.grading,10000);
    compare("south",fx.moonDust,100);
    // Fill the aperture in the shadow pass only. The camera still sees the same room.
    auto blocked = world_.snapshot();
    blocked.lights = activeLights();
    const auto visible = blocked.boxes;
    blocked.boxes.push_back({ObjectId::ThinWall,{{16,2.35f,-10.88f},{3.6f,1.5f,.1f}},1,CollisionMask::Light});
    const auto sealed = [&](bool dust) {
        const auto player = playerTransform();
        auto overlay = sceneOverlay(blocked,player);
        overlay.environment.moonDust = dust;
        overlay.presentation = true;
        renderer_.drawLitScene(w,h,currentView(player),blocked,player,false,guards_,{},{},{},overlay,&visible);
        std::vector<unsigned char> pixels(w*h*4);
        glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        return pixels;
    };
    require(sealed(true)==sealed(false),"M32c dust behind closed aperture");
    place({15.4f,0,-32.1f},-1.43f,-.12f);
    compare("west",fx.moonDust,100);
    const auto frozen = capture();
    wait(1,esc);
    wait(20);
    require(capture()==frozen,"M32c paused dust");
    wait(1,esc);
    place({14.45f,0,-35.22f},-2.45f,-.16f);
    capture("west-side");
    place({14.77f,0,-31.3f},-1.46f,-.18f);
    capture("west-near");
    place({17.05f,0,-15.24f},3.09f,-.12f);
    capture("south-near");
    place({35.5f,0,-15.1f},0);
    compare("security",fx.grading,10000);
    place({22.1f,0,-42.5f},1.5707963f,.12f);
    compare("closed",fx.exhibitGlow,0);
    place({29.8f,0,-42.5f},-1.5707963f);
    wait(1,use);
    wait(36);
    require(caseOpen_ && caseLiftProgress_>.45f && caseLiftProgress_<.6f,"M32c lift");
    capture("lift");
    const auto lift = sceneOverlay(world_.snapshot(),playerTransform());
    require(lift.exhibitCenter && lift.glowPhase==caseLiftProgress_,"M32c lift glow not synchronized");
    wait(40);
    require(caseLiftProgress_==1 && !session_.carrying(),"M32c cover");
    capture("window");
    place({22.75f,0,-42.5f},1.5707963f,.22f);
    compare("open",fx.exhibitGlow,50);
    wait(1,use);
    wait(8);
    require(session_.carrying(),"M32c pickup");
    compare("pickup",fx.exhibitGlow,20);
    const auto pulling = capture();
    wait(1,esc);
    wait(20);
    require(pulling==capture(),"M32c paused pickup");
    wait(1,esc);
    wait(20);
    compare("gone",fx.exhibitGlow,0);
    wait(1,reset);
    require(!sceneOverlay(world_.snapshot(),playerTransform()).exhibitCenter,"M32c reset");
    place({9.8f,0,-9.95f},0);
    camera_.togglePerspective();
    for (int i=0; i<220 && guards_[3].alert()<.8f; ++i) wait(1);
    require(session_.playing() && guards_[3].alert()>=.8f,"M32c alert fixture");
    for (bool on : {false,true}) {
        fx.grading = on;
        capture(on ? "warning" : "warning-off",true);
        const auto& items = worldHud_.items();
        const auto icon = std::find_if(items.begin(),items.end(),[](const WorldHud::Item& item) {
            return item.icon==WorldHud::Icon::Danger;
        });
        require(icon!=items.end() && icon->value==guards_[3].alert() && hud_.feedback(settings_).z>0,
                "M32c missing alert marker or vignette");
    }
}

void Application::verifyMilestone32d() {
    const auto require = [](bool ok, const char* error) {
        if (!ok) throw std::runtime_error(error);
    };
    constexpr int w = 1920, h = 1080;
    auto window = window_.handle();
    glfwSetWindowAttrib(window,GLFW_DECORATED,GLFW_FALSE);
    glfwSetWindowSize(window,w,h);
    glfwPollEvents();
    const auto capture = [&](std::string name) {
        drawScreen(w,h);
        std::vector<unsigned char> pixels(w*h*4);
        glReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        saveFrame(("film-"+name+".bmp").c_str(),w,h,pixels);
        require(!glGetError(),"M32d rendering");
    };
    InputActions enter,down,esc,reset,move;
    enter.confirm = esc.pause = reset.resetScene = move.interact = move.throwDecoy = true;
    down.menuStep = 1;
    move.forward = 1;
    move.lookX = 80;
    const auto wait = [&](int ticks, InputActions action = {}) {
        for (int i=0; i<ticks; ++i) advance(fixedStep,action);
    };
    const auto home = [&]() {
        wait(1,esc);
        wait(4,down);
        wait(1,enter);
        require(session_.state()==SessionState::Title && !sequence_.active(),"M32d home");
    };
    const auto view = [&]() { return sequence_.view(currentView(playerTransform())); };
    const auto spawn = player_.position(), patrol = guards_[1].position();
    std::ofstream timings;
    if (GetEnvironmentVariableW(L"UMBRA_TEST_FILM_BENCH",nullptr,0))
        timings.open("film-timings.csv");
    const auto benchmark = [&](const char* name, int frames) {
        if (!timings.is_open()) return;
        const auto saved = sequence_;
        for (int round=0; round<3; ++round) {
            for (int j=0; j<2; ++j) {
                const bool enabled = (round+j)%2;
                sequence_ = enabled ? saved : CameraSequence{};
                for (int i=-16; i<frames; ++i) {
                    const double start = glfwGetTime();
                    if (i>=0 && enabled) sequence_.advance(fixedStep,false);
                    drawScreen(w,h);
                    glFinish();
                    const double ms = (glfwGetTime()-start)*1000;
                    if (i>=0) timings << name << ',' << round << ',' << enabled << ',' << ms << '\n';
                }
            }
        }
        sequence_ = saved;
    };
    const auto normal = currentView(playerTransform());
    wait(2,enter);
    benchmark("opening",384);
    auto previous = view();
    for (int i=0; i<384; ++i) {
        require(sequence_.active(),"M32d short opening");
        if (i%48==0 || i==383) capture(std::to_string(i));
        if (i==90) {
            wait(1,esc);
            wait(60);
            require(session_.state()==SessionState::Paused && view().eye.x==previous.eye.x,"M32d pause");
            wait(1,esc);
        }
        wait(1,move);
        const auto now = view();
        require(!collision_.castSegment(previous.eye,now.eye,CollisionMask::Camera,.14f),"M32d path clipped");
        require(std::hypot(now.eye.x-previous.eye.x,now.eye.z-previous.eye.z)<.08f &&
                std::abs(now.forward.z-previous.forward.z)<.03f,"M32d discontinuity");
        previous = now;
    }
    require(!sequence_.active() && !session_.elapsed() && !session_.alerts() &&
            guards_[1].position().x==patrol.x && guards_[1].position().z==patrol.z &&
            player_.position().x==spawn.x && player_.position().z==spawn.z &&
            view().eye.x==normal.eye.x && view().lens==normal.lens,"M32d handoff");
    capture("play");
    wait(1,move);
    require(session_.elapsed()>0,"M32d controls");
    home();
    wait(2,enter);
    wait(30);
    wait(1,enter);
    require(!sequence_.active() && !session_.elapsed(),"M32d skip");
    wait(1,reset);
    require(!sequence_.active(),"M32d reset");
    const auto exit = world_.definition().exit;
    session_.step(fixedStep,spawn,exit,1,DetectionSource{DetectionKind::Guard,100});
    wait(1,enter);
    require(session_.playing() && !sequence_.active(),"M32d retry");
    const auto finish = [&]() {
        session_.collect();
        player_.spawn({exit.center.x,0,exit.center.z},-1.57f);
        camera_.face(-1.57f);
        world_.updateRegion(player_.position());
        wait(1);
        require(session_.state()==SessionState::Escaped,"M32d extraction");
    };
    finish();
    require(sequence_.active(),"M32d no departure");
    const double time = session_.elapsed();
    const auto rank = session_.rank();
    benchmark("departure",96);
    wait(48);
    capture("exit");
    wait(49);
    require(!sequence_.active() && session_.elapsed()==time && session_.rank()==rank &&
            view().lens<normal.lens,"M32d result");
    capture("result");
    wait(1,enter);
    require(session_.playing() && !sequence_.active(),"M32d replay");
    finish();
    wait(1,enter);
    require(!sequence_.active() && session_.state()==SessionState::Escaped,"M32d exit skip");
    wait(1,enter);
    home();
    settingsFile_ = std::filesystem::current_path()/"m32d-test"/"settings.json";
    wait(1,down);
    wait(1,enter);
    wait(11,down);
    wait(1,enter);
    wait(11,down);
    wait(20);
    capture("menu");
    wait(1,enter);
    require(!settings_.environment.opening && settings_.environment.departure,"M32d independent switches");
    wait(1,down);
    wait(1,enter);
    const auto saved = Settings::load(settingsFile_).environment;
    require(!saved.opening && !saved.departure && saved.exhibitGlow,"M32d settings");
    wait(2,esc);
    down.menuStep = -1;
    wait(1,down);
    wait(2,enter);
    require(session_.playing() && !sequence_.active(),"M32d opening off");
    finish();
    require(!sequence_.active(),"M32d departure off");
}

void Application::verifyMilestone32e() {
    const auto require = [](bool ok,const char* error) {
        if (!ok) throw std::runtime_error(error);
    };
    audio_.load(assetRoot_/"audio");
    const auto samples = [&](int n=22050) {
        std::vector<short> pcm(n);
        audio_.render(pcm.data(),n);
        return pcm;
    };
    const auto peak = [](const std::vector<short>& data) {
        int value = 0;
        for (short x : data) value = std::max(value,std::abs(int(x)));
        return value;
    };
    for (int i=int(Cue::Bell); i<int(Cue::Count); ++i) {
        audio_.reset();
        audio_.play(Cue(i));
        require(peak(samples())>1000,"M32e missing event");
    }
    audio_.reset();
    audio_.play(Cue::Bell);
    const auto bell = samples();
    audio_.play(Cue::Glass);
    const auto glass = samples();
    audio_.play(Cue::Bell);
    audio_.play(Cue::Glass);
    const auto both = samples();
    for (std::size_t i=0;i<both.size();++i)
        require(both[i]==bell[i]+glass[i],"M32e interrupted cue");
    // Compare time-aligned PCM from both sides of the actual garden door.
    constexpr int rate = 22050, period = 42*rate-rate/5;
    audio_.reset();
    audio_.listen("A",{-5,1,-4},0,true);
    const auto night = samples(2*period+rate);
    require(peak(night)>500 && peak(night)<2500,"M32e night level");
    // Compare after the initial fade-in, which only occurs on the first play.
    for (int i=period; i<period+rate; ++i)
        require(std::abs(night[i]-night[period+i])<2,"M32e loop phase");
    require(std::abs(night[period]-night[period-1])<1000,"M32e loop seam");
    audio_.reset();
    audio_.listen("C",{},0,true);
    require(!peak(samples(5*rate)),"M32e unexpected reception ambience");
    audio_.reset();
    int offset = 0;
    double previousOutdoor = 0;
    std::ofstream review("m32e-door.pcm",std::ios::binary);
    for (float x : {11.f,12.f,13.f,12.f,11.f}) {
        const Vec3 door{x,1,-17};
        const auto* region = world_.regionAt(door);
        require(region!=nullptr,"M32e missing B/C door");
        audio_.listen(region->name,door,0,true);
        const auto pcm = samples(rate);
        review.write(reinterpret_cast<const char*>(pcm.data()),rate*sizeof(short));
        const double outdoor = (13.f-x)*.5;
        // Reference tracks include the start-up fade. Carry the actual end
        // gain across direction changes, even before a fade has settled.
        for (int i=0; i<rate; ++i) {
            const double decay = std::pow(1-.00023,i+1);
            const double gain = outdoor+(previousOutdoor-outdoor)*decay;
            const double weight = gain/(1-std::pow(1-.00023,offset+i+1));
            const double expected = weight*night[offset+i];
            require(std::abs(pcm[i]-expected)<4,"M32e door crossfade");
            if (i==rate-1) previousOutdoor = gain;
        }
        offset += rate;
    }
    audio_.configure(true,false);
    audio_.listen("B",{11,1,-17},0,true);
    samples(2*rate);
    require(!peak(samples()),"M32e residual outdoor audio");
    audio_.configure(true,true);
    audio_.reset();
    audio_.listen("A",{-24,.72f,-1.4f},0,true);
    const auto nearWater = samples();
    // Isolate the water from the synchronized cricket loop before measuring it.
    double waterPeak = 0;
    double waterEnergy = 0;
    for (int i=0; i<rate; ++i) {
        const double water = nearWater[i]-night[i];
        waterPeak = std::max(waterPeak,std::abs(water));
        if (i>=rate/2) waterEnergy += water*water;
    }
    const double waterRms = std::sqrt(waterEnergy/(rate/2));
    std::printf("M32e fountain peak %.0f RMS %.2f\n",waterPeak,waterRms);
    require(std::abs(waterPeak-3756*.25)<3,"M32e fountain peak");
    require(std::abs(waterRms-1020*.25)<2,"M32e fountain mix level");
    audio_.listen("A",{-5,1,-4},0,true);
    samples(44100);
    require(peak(samples())<3000,"M32e fountain out of range");
    audio_.listen("G",{},0,true);
    require(peak(samples(128))>0,"M32e abrupt outdoor cut");
    samples(2*rate);
    require(!peak(samples()),"M32e unexpected gallery ambience");
    audio_.listen("G",{},1,true);
    const auto hum = samples();
    audio_.listen("G",{},0,true);
    samples(22050);
    const auto stopped = samples();
    audio_.reset();
    audio_.listen("G",{},0,true);
    samples(22178);
    require(samples()!=hum,"M32e missing monitor");
    samples(22050);
    require(samples()==stopped,"M32e residual monitor");
    audio_.configure(false,true);
    audio_.play(Cue::Glass);
    require(!peak(samples()),"M32e master mute");
    audio_.configure(true,false);
    audio_.listen("C",{},1,true);
    require(!peak(samples()),"M32e ambience mute");

    InputActions enter,reset,use,esc;
    enter.confirm = reset.resetScene = use.interact = esc.pause = true;
    const auto wait = [&](int n,InputActions input={}) {
        while (n-->0) advance(fixedStep,input);
    };
    wait(3,enter);
    holdPatrol_ = true;
    player_.spawn({35.5f,0,-15.1f},0);
    camera_.face(0);
    world_.updateRegion(player_.position());
    wait(12);
    wait(1,use);
    require(!monitors_[0].active() && peak(samples())>1000,"M32e shutdown");
    wait(1,esc);
    const auto remaining = monitors_[0].remaining();
    wait(60);
    require(remaining==monitors_[0].remaining() && !peak(samples()),"M32e suspended timer");
    wait(1,esc);
    wait(295);
    require(!peak(samples()),"M32e premature warning");
    wait(10);
    require(peak(samples())>1000 && !monitors_[0].active(),"M32e missing warning");
    wait(60);
    require(peak(samples())>1000 && monitors_[0].active(),"M32e recovery");
    wait(1,use);
    wait(1,reset);
    require(!peak(samples()),"M32e stale reset cue");
    const auto place = [&](Vec3 feet,float yaw) {
        player_.spawn(feet,yaw);
        camera_.face(yaw);
        world_.updateRegion(feet);
        holdPatrol_ = true;
        wait(12);
    };
    place({29.8f,0,-42.5f},-1.5707963f);
    wait(1,use);
    require(caseOpen_ && peak(samples(44100))>1000,"M32e lift");
    wait(76);
    place({22.75f,0,-42.5f},1.5707963f);
    wait(1,use);
    require(session_.carrying() && peak(samples())>1000,"M32e pickup");
    const auto exit = world_.definition().exit;
    place({exit.center.x,0,exit.center.z},-1.57f);
    require(session_.state()==SessionState::Escaped && peak(samples(44100))>1000,"M32e escape");
    wait(2,enter);
    settingsFile_ = std::filesystem::current_path()/"m32e-test"/"settings.json";
    wait(1,esc);
    titleMenu_.open(TitleMenu::Page::Environment,int(menuText::environmentItems.size())-2);
    wait(1,enter);
    const auto saved = Settings::load(settingsFile_);
    require(!saved.environment.ambience && saved.sound,"M32e separate setting");
    wait(1,enter);
    std::array<short,368> frame{};
    for (bool enabled : {false,true}) {
        audio_.configure(enabled,true);
        std::vector<double> times;
        for (int i=0;i<1800;++i) {
            const auto start = glfwGetTime();
            audio_.listen("A",{-24,1,-1},1,true);
            if (i%30==0) audio_.play(Cue::Bell);
            if (i%45==0) audio_.play(Cue::Glass);
            audio_.render(frame.data(),int(frame.size()));
            if (i>=60) times.push_back(1000*(glfwGetTime()-start));
        }
        std::sort(times.begin(),times.end());
        std::printf("M32e mix %d P95 %.5f ms\n",enabled,times[times.size()*95/100]);
    }
    if (GetEnvironmentVariableW(L"UMBRA_TEST_WAVEOUT",nullptr,0)) {
        require(audio_.open(),"M32e device");
        audio_.reset();
        audio_.play(Cue::Bell);
        for (int i=0;i<50;++i) {
            audio_.pump(i>=15 && i<20);
            Sleep(16);
        }
    }
}

void Application::runChecks() {
    if (mode_ == RunMode::Milestone32eTest) {
        verifyMilestone32e();
        return;
    }
    if (mode_ == RunMode::Milestone32dTest) {
        verifyMilestone32d();
        return;
    }
    if (mode_ == RunMode::Milestone32cTest) {
        verifyMilestone32c();
        return;
    }
    if (mode_ == RunMode::Milestone32bTest) {
        verifyMilestone32b();
        return;
    }
    if (mode_ == RunMode::Milestone32aTest) {
        verifyMilestone32a();
        return;
    }
    if (mode_ == RunMode::Milestone31eTest) {
        verifyMilestone31e();
        return;
    }
    if (mode_ == RunMode::Milestone31dTest) {
        verifyMilestone31d();
        return;
    }
    if (mode_ == RunMode::Milestone31cTest) {
        verifyMilestone31c();
        return;
    }
    if (mode_ == RunMode::Milestone31bTest) {
        verifyMilestone31b();
        return;
    }
    if (mode_ == RunMode::Milestone31aTest) {
        verifyMilestone31a();
        return;
    }
    if (mode_ == RunMode::Milestone2Test) {
        verifyMilestone2();
        return;
    }
    if (mode_ == RunMode::Milestone3Test) {
        verifyMilestone3();
        return;
    }
    if (mode_ == RunMode::Milestone4Test) {
        verifyMilestone4();
        return;
    }
    if (mode_ == RunMode::Milestone5Test) {
        verifyMilestone5();
        return;
    }
    if (mode_ == RunMode::Milestone6Test) {
        verifyMilestone6();
        return;
    }
    if (mode_ == RunMode::Milestone7Test) {
        verifyMilestone7();
        return;
    }
    if (mode_ == RunMode::Milestone8Test) {
        verifyMilestone8();
        return;
    }
    if (mode_ == RunMode::Milestone9Test) {
        verifyMilestone9();
        return;
    }

    if (mode_ == RunMode::Milestone10Test) {
        verifyMilestone10();
        return;
    }
    if (mode_ == RunMode::Milestone11Test) {
        verifyMilestone11();
        return;
    }
    if (mode_ == RunMode::Milestone12Test) {
        verifyMilestone12();
        return;
    }
    if (mode_ == RunMode::Milestone13Test) {
        verifyMilestone13();
        return;
    }
    if (mode_ == RunMode::Milestone14Test) {
        verifyMilestone14();
        return;
    }
    if (mode_ == RunMode::Milestone15Test) {
        verifyMilestone15();
        return;
    }
    if (mode_ == RunMode::Milestone16Test) {
        verifyMilestone16();
        return;
    }
    if (mode_ == RunMode::Milestone17Test) {
        verifyMilestone17();
        return;
    }
    if (mode_ == RunMode::Milestone18Test) {
        verifyMilestone18();
        return;
    }

    if (mode_ == RunMode::Milestone24Test) {
        verifyMilestone24();
        return;
    }
    if (mode_ == RunMode::Milestone27bTest) {
        verifyMilestone27b();
        return;
    }
    if (mode_ == RunMode::Milestone30Test) {
        verifyMilestone30();
        return;
    }
    if (mode_ == RunMode::Milestone28Test) {
        verifyMilestone28();
        return;
    }
    if (mode_ == RunMode::Milestone23Test) {
        verifyMilestone23();
        return;
    }
    if (mode_ == RunMode::Milestone22Test) {
        verifyMilestone22();
        return;
    }
    if (mode_ == RunMode::Milestone20Test) {
        verifyMilestone20();
        return;
    }
    if (mode_ == RunMode::Milestone19Test) {
        verifyMilestone19();
        return;
    }
}

void Application::verifyMilestone30() {
    const auto require = [](bool pass, const char* message) {
        if (!pass) throw std::runtime_error(std::string("M30: ") + message);
    };
    const auto distance = [](Vec3 a, Vec3 b) {
        return std::hypot(a.x-b.x, a.y-b.y, a.z-b.z);
    };
    InputActions start;
    start.confirm = true;
    advance(fixedStep,start);
    advance(fixedStep,start);
    advance(fixedStep,start); // Skip opening.
    const Vec3 sideLight = {4,2,3};
    const auto upright = playerProbePoints(playerTransform(),sideLight);
    InputActions low;
    low.crouch = true;
    for (int i=0;i<40;++i) advance(fixedStep,low);
    const auto down = playerProbePoints(playerTransform(),sideLight);
    require(std::abs(upright[0].y-down[0].y-.51f)<.001f &&
            std::abs(upright[1].y-down[1].y-.30f)<.001f &&
            std::abs(upright[2].y-down[2].y-.072f)<.001f &&
            playerMotion_.pose().crouch>.99f,"crouch probes or pose");
    InputActions pause;
    pause.pause = true;
    advance(fixedStep,pause);
    const auto frozen = playerMotion_.pose();
    const auto patrol = guardMotions_.at(1).pose();
    for (int i=0;i<30;++i) advance(fixedStep,{});
    require(playerMotion_.pose().time==frozen.time && playerMotion_.pose().sway==frozen.sway &&
            guardMotions_[1].pose().time==patrol.time && guardMotions_[1].pose().scan==patrol.scan,
            "motion continued during pause");
    advance(fixedStep,pause);
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep,reset);
    require(playerMotion_.pose().time==0 && guardMotions_[1].pose().time==0 &&
            !player_.crouching() && particles_.active().empty(),"restart retained animation state");

    for (float speed : {1.f,1.5f,3.f,5.f}) {
        CharacterMotion motion;
        MotionInput input{{},{0,0,speed/60},0,speed==1.5f,speed==1.f};
        int contacts = 0, planted = 0;
        for (int tick=0;tick<120;++tick) {
            const auto before = motion.pose();
            input.feet.z += input.delta.z;
            if (motion.animate(input,float(fixedStep))) ++contacts;
            const auto pose = motion.pose();
            for (int i=0;i<2;++i) {
                const auto a = before.feetOffset[i], b = pose.feetOffset[i];
                if (tick>15 && a.y==0 && b.y==0) {
                    require(std::abs(b.z+input.delta.z-a.z)<.0001f,"support foot slipped");
                    ++planted;
                }
            }
        }
        require(contacts>=3 && planted>60,"missing contacts");
        input.yaw = 1.57f;
        input.delta = {};
        motion.animate(input,float(fixedStep));
        require(motion.pose().head>motion.pose().body && motion.pose().body>0 &&
                motion.pose().recoil>0,"turn lead or stopping recoil");
    }

    const Transform crate = world_.transform(static_cast<ObjectId>(54));
    CharacterMotion push;
    MotionInput input{{28,0,-52.02f},{},0,false,true,&crate};
    for (int i=0;i<40;++i) push.animate(input,float(fixedStep));
    const auto pose = push.pose();
    for (auto hand : pose.hands)
        require(std::abs(input.feet.z+hand.z+.038f-crate.center.z+crate.halfSize.z)<.001f,
                "palm missed box face");
    require(pose.grip>.99f && pose.hands[1].x-pose.hands[0].x>.35f,"grip did not settle");

    int lamps = 0;
    for (const auto& guard : guards_) {
        if (!guard.flashlight()) continue;
        ++lamps;
        CharacterMotion motion;
        MotionInput move{guard.position(),{},guard.yaw(),false,false,nullptr,true,false,0,true};
        for (int i=0;i<40;++i) motion.animate(move,float(fixedStep));
        const auto sweep = *guard.flashlight(motion.pose());
        require(std::abs(motion.pose().scan)>.09f,"no flashlight sweep");
        move.alert = .8f;
        for (int i=0;i<40;++i) motion.animate(move,float(fixedStep));
        const auto raised = *guard.flashlight(motion.pose());
        Vec3 hand;
        characterParts(guard.position(),guard.yaw(),1.72f,motion.pose(),true,&hand);
        const auto parts = styledParts(guard.position(),guard.yaw(),1.72f,motion.pose(),true);
        require(distance(parts.back().transform.center,hand)<.001f &&
                std::abs(distance(hand,raised.position)-.20f)<.001f &&
                raised.direction.y>sweep.direction.y+.1f,"flashlight detached or not raised");
    }
    require(lamps==2,"unexpected flashlight count");
    std::printf("M30 contacts, reaction, grip, crouch probes, flashlight, pause and restart passed.\n");
}

void Application::verifyMilestone28() {
    const auto at = [&](Vec3 feet) {
        player_.spawn(feet, 0);
        world_.updateRegion(feet);
        return world_.currentLook();
    };
    // Walk each doorway in its authored direction, including the westbound F/G seam.
    for (const auto& region : world_.definition().regions) {
        if (!region.lookTransition) continue;
        const auto axis = region.lookTransition->axis;
        const auto& bounds = region.bounds.front();
        const float radius = std::abs(axis.x)*bounds.halfSize.x + std::abs(axis.z)*bounds.halfSize.z;
        const auto sample = [&](float d) {
            return at({bounds.center.x + axis.x*d, 0, bounds.center.z + axis.z*d});
        };
        const auto from = sample(-radius - .01f);
        const auto to = sample(radius + .01f);
        for (int i = 0; i < 17; ++i) {
            const float t = (i + .5f) / 17;
            const auto look = sample((2*t - 1)*radius);
            if (!from || !to || !look || look->environment != from->environment ||
                look->nextEnvironment != to->environment ||
                std::abs(look->environmentMix - t*t*(3 - 2*t)) > .0001f)
                throw std::runtime_error("M30e: reflection discontinuity at " + region.name);
        }
    }
    const auto garden = at({11.67f, 0, -17});
    const auto seam = at({12, 0, -17});
    const auto hall = at({12.33f, 0, -17});
    if (!garden || !seam || !hall ||
        garden->environment != Environment::Garden || hall->environment != Environment::Gallery ||
        seam->environment != garden->environment || seam->nextEnvironment != hall->environment ||
        std::abs(seam->environmentMix - .5f) > .0001f ||
        std::abs(seam->ambientStrength - .5f * (garden->ambientStrength + hall->ambientStrength)) > .0001f ||
        !at({26.67f, 0, -29.2f}) || world_.region()->name != "G") {
        throw std::runtime_error("M28: missing or discontinuous doorway look");
    }
    at({35.25f, 0, -30.6f});
    const auto player = playerTransform();
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto compare = [&](bool lookEnabled, PostEffects effects, bool outline) {
        renderer_.setNightLook(lookEnabled);
        renderer_.setPostEffects(effects);
        renderer_.setOutline(outline);
        drawFrame(width, height);
        glFinish();
        auto scene = world_.snapshot();
        scene.lights = activeLights();
        const auto gpu = renderer_.pollLightProbes(scene);
        if (!gpu) throw std::runtime_error("M28: missing gameplay probe after rendering");
        return std::make_pair(sampleCpuExposure(scene.lights, collision_, player), gpu->exposures.at(0));
    };
    const auto baseline = compare(false, {false, false, true}, false);
    renderer_.setSurfaceDetail(false);
    const auto plain = compare(true, {false, true, true}, true);
    renderer_.setSurfaceDetail(true);
    const auto styled = compare(true, {false, true, true}, true);
    const auto contact = compare(true, {true, true, true}, true);
    renderer_.setGalleryComparison(true, false);
    const auto matte = compare(true, {true, true, true}, true);
    renderer_.setGalleryComparison(true, true);
    const auto effectsOff = compare(true, {false, false, false}, false);
    if (baseline.first.total() < .2f) throw std::runtime_error("M28: expected a meaningful lit baseline");
    for (std::size_t i = 0; i < baseline.first.points.size(); ++i) {
        if (std::abs(baseline.first.points[i] - baseline.second.points[i]) > .06f ||
            std::abs(contact.first.points[i] - matte.first.points[i]) > .00001f ||
            std::abs(contact.second.points[i] - matte.second.points[i]) > .00001f ||
            std::abs(contact.first.points[i] - styled.first.points[i]) > .00001f ||
            std::abs(contact.second.points[i] - styled.second.points[i]) > .00001f ||
            std::abs(plain.first.points[i] - styled.first.points[i]) > .00001f ||
            std::abs(plain.second.points[i] - styled.second.points[i]) > .00001f ||
            std::abs(baseline.first.points[i] - styled.first.points[i]) > .00001f ||
            std::abs(baseline.second.points[i] - styled.second.points[i]) > .00001f ||
            std::abs(styled.first.points[i] - effectsOff.first.points[i]) > .00001f ||
            std::abs(styled.second.points[i] - effectsOff.second.points[i]) > .00001f)
            throw std::runtime_error("M28: visual settings altered gameplay exposure");
    }
    std::printf("M28 look, grade, bloom and outline left gameplay exposure unchanged: CPU %.4f GPU %.4f\n",
                styled.first.total(), styled.second.total());
}

void Application::verifyMilestone27b() {
    const auto require = [](bool good, const char* reason) {
        if (!good) throw std::runtime_error(std::string("M27b: ") + reason);
    };
    const auto place = [&](Vec3 feet) { player_.spawn(feet, 0); world_.updateRegion(feet); };
    const auto snap = [&] {
        auto scene = world_.snapshot();
        scene.lights = activeLights();
        return scene;
    };
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    advance(fixedStep, start);
    advance(fixedStep,start); // Skip opening.
    require(guards_.size() == 5 && guards_.front().id() == 100 && world_.definition().guards.front().hearingDistance == 0,
            "wrong guard setup");
    require(!world_.breakLight(ObjectId::LampHead), "protected lamp can be broken");
    const float crate = world_.transform(ObjectId::Crate).center.x;
    const Vec3 guardBefore = guards_[1].position();
    InputActions debug;
    debug.holdPatrol = debug.toggleLight = debug.moveCrate = true;
    advance(fixedStep, debug);
    require(!holdPatrol_ && world_.light().enabled && world_.transform(ObjectId::Crate).center.x == crate &&
            guards_[1].position().x != guardBefore.x, "public debug actions affect gameplay");

    place({12, 0, -17});
    auto previous = snap();
    require(world_.region()->name == "B/C" && previous.lights[0].id == 9001 && previous.lights[1].id == 310 &&
            previous.lights[2].id == 101 && previous.lights[3].id == 104 &&
            previous.lights[maxExposureLights].id == 200, "B/C has the wrong seam slots");
    const auto oldProbe = playerTransform();
    require(renderer_.captureLightProbes(previous, &oldProbe, 1), "cannot submit an old-region probe");
    place({35.5f, 0, -21});
    auto changed = snap();
    require(world_.region()->name == "D/F" && changed.generation != previous.generation &&
            changed.lights[1].id == 104 && changed.lights[2].id == 311 && changed.lights[3].id == 4 &&
            changed.lights[maxExposureLights].id == 200, "D/F did not bind the expected IDs");
    glFinish();
    require(!renderer_.pollLightProbes(changed), "stale GPU/PBO readback survived switch");
    PlayerExposure exposure;
    exposure.update(changed, playerTransform(), std::nullopt);
    require(!exposure.usesGpu(), "new region did not begin on CPU");
    for (Vec3 feet : {Vec3{21, 0, -29}, Vec3{21, 0, -31}, Vec3{17, 0, -29}}) {
        place(feet);
        const auto player = playerTransform();
        const auto scene = snap();
        require(renderer_.captureLightProbes(scene, &player, 1), "cannot submit gallery probe");
        glFinish();
        const auto ready = renderer_.pollLightProbes(snap());
        require(ready && ready->generation == scene.generation, "new-region readback did not arrive");
        const auto cpu = sampleCpuExposure(scene.lights, collision_, player);
        for (std::size_t i = 0; i < cpu.points.size(); ++i)
            require(std::abs(cpu.points[i] - ready->exposures[0].points[i]) < .06f, "gallery CPU/GPU mismatch");
    }

    const auto checkExposure = [&](Vec3 feet) {
        place(feet);
        const auto player = playerTransform();
        const auto scene = snap();
        require(renderer_.captureLightProbes(scene, &player, 1), "cannot submit interior probe");
        glFinish();
        const auto ready = renderer_.pollLightProbes(snap());
        require(ready && ready->frame == scene.frame, "stale interior probe");
        const auto cpu = sampleCpuExposure(scene.lights, collision_, player);
        const auto gpu = ready->exposures[0];
        std::printf("Interior %.2f %.2f: CPU %.3f %.3f %.3f GPU %.3f %.3f %.3f\n",
                    feet.x, -feet.z, cpu.points[0], cpu.points[1], cpu.points[2],
                    gpu.points[0], gpu.points[1], gpu.points[2]);
        for (std::size_t i = 0; i < cpu.points.size(); ++i)
            require(std::abs(cpu.points[i] - gpu.points[i]) < .06f, "interior CPU/GPU mismatch");
        return cpu.total();
    };
    // An isolated observer faces south at the same distance in both samples.
    const auto moonAlert = [&](float x) {
        const float exposure = checkExposure({x,0,-13.70f});
        GuardRoute route{104, {{x,0,-16.4f}}, std::nullopt, 0.f};
        GuardAI observer(route);
        for (int i = 0; i < 30; ++i)
            observer.step(1.f/60, playerTransform(), exposure, collision_, true);
        std::printf("Moon at %.2f: light %.3f alert %.3f\n", x, exposure, observer.alert());
        return observer.alert();
    };
    const float litAlert = moonAlert(15.98f);
    const float shadowAlert = moonAlert(15.47f);
    require(litAlert > .1f && shadowAlert == 0, "column shadow did not protect the player");
    unsigned wallCount = 0;
    for (const auto& lamp : world_.regionalLights()) {
        if (!lamp.wallLamp) continue;
        ++wallCount;
        const Vec3 feet{lamp.position.x, 0, lamp.position.z};
        require(checkExposure(feet) > .35f, "wall fixture did not illuminate the lane");
        const auto lights = activeLights();
        const auto lit = std::find_if(lights.begin(), lights.begin()+maxExposureLights,
            [&](const auto& l) { return l.enabled && l.id == lamp.id; });
        require(lit != lights.begin()+maxExposureLights && lit->intensity > 0,
                "wall fixture missing from exposure slots");
        // Directly overhead the cap can saturate. Also compare the gradient inside the cone.
        Vec3 edge = feet;
        if (feet.x < 13) edge.x += .95f;
        else edge.z += feet.z < -30 ? .95f : -.95f;
        const float shoulder = checkExposure(edge);
        require(shoulder > 0 && shoulder < 1, "expected unsaturated wall lamp sample");
    }
    require(wallCount == 8, "wall lamp inventory changed");
    place({12.57f, 0, -13.9f});
    const auto clockBefore = session_.elapsed();
    const auto beforeCompare = guards_[1].position();
    const auto frozenPlayer = player_.position();
    InputActions compare;
    compare.toggleWallLamp = true;
    advance(fixedStep, compare);
    InputActions move;
    move.forward = 1;
    move.throwDecoy = move.interact = true;
    advance(.2, move);
    require(comparingWallLamps_ && session_.elapsed() == clockBefore && !noises_.flying() &&
            guards_[1].position().x == beforeCompare.x && player_.position().z == frozenPlayer.z &&
            activeLights()[2].enabled, "wall comparison allowed simulation or disabled a live light");
    advance(fixedStep, compare);
    require(!comparingWallLamps_ && activeLights()[2].enabled && !decoyPending_ && !interactPending_,
            "wall lamp comparison did not resume cleanly");
    place({35.5f, 0, -15.10f});
    InputActions use;
    use.interact = true;
    advance(fixedStep, use);
    require(monitors_[0].remaining() > 5.9f && !activeLights()[maxExposureLights].enabled,
            "panel did not dim the active monitor slot");
    const float remaining = monitors_[0].remaining();
    const auto generation = world_.generation();
    const auto guard = guards_[1].position();
    advance(fixedStep, compare);
    advance(.25, move);
    advance(fixedStep, compare);
    require(monitors_[0].remaining() == remaining && world_.generation() == generation,
            "K comparison changed the shutdown window or lighting generation");
    InputActions pause;
    pause.pause = true;
    advance(fixedStep, pause);
    advance(.25, {});
    require(monitors_[0].remaining() == remaining && guards_[1].position().x == guard.x &&
            world_.generation() == generation, "pause changed monitor time, patrol, or slots");
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    require(monitors_[0].active() && !caseOpen_ && !session_.carrying() && world_.region()->name == "A",
            "restart did not restore defaults");
    for (const auto& route : world_.definition().guards) {
        for (std::size_t i = 0; i < route.waypoints.size(); ++i) {
            const auto a = route.waypoints[i];
            const auto b = route.waypoints[(i + 1) % route.waypoints.size()];
            const Capsule capsule{a, .28f, 1.7f};
            const Vec3 end = collision_.moveCapsule(capsule, {b.x-a.x, b.y-a.y, b.z-a.z});
            require(!collision_.overlaps(capsule) && std::hypot(end.x-b.x, end.z-b.z) < .005f,
                    "patrol leg intersects geometry");
        }
    }
    const auto glassPane = [&](Vec3 from, Vec3 to) {
        const auto solid = collision_.castSegment(from, to, CollisionMask::Solid);
        const auto camera = collision_.castSegment(from, to, CollisionMask::Camera);
        require(solid && camera && solid->object == camera->object &&
                !collision_.castSegment(from, to, CollisionMask::Sight) &&
                !collision_.castSegment(from, to, CollisionMask::Light), "observation pane is not solid and transparent");
    };
    glassPane({7.8f, 1.3f, -9.7f}, {8.6f, 1.3f, -9.7f});
    glassPane({28, 1.4f, -42.5f}, {26, 1.4f, -42.5f});
    const auto& gateGuard = guards_[3];
    require(gateGuard.id() == 103 &&
            !collision_.castSegment({5, 1.3f, -3.55f}, gateGuard.eye(), CollisionMask::Sight) &&
            !collision_.castSegment(gateGuard.eye(), {3.35f, .13f, -7.4f}, CollisionMask::Sight),
            "guard, throw position and bell landing are not visible through W8");
    place({5, 0, -3.55f});
    camera_.face(std::atan2(-1.65f, 3.85f));
    InputActions bell;
    bell.throwDecoy = true;
    advance(fixedStep, bell);
    for (int i = 0; i < 58; ++i) advance(fixedStep, {});
    require(gateGuard.investigatingDecoy(), "bell did not draw the gate guard after glazing");
    advance(fixedStep, reset);

    place({29.8f, 0, -42.5f});
    camera_.face(-1.5707963f);
    require(world_.region()->name == "F" && caseSwitchInReach(), "console is not reachable inside the observation room");
    const auto initialCover = world_.transform(ObjectId::DisplayGlass);
    const auto verifyCoverView = [&] {
        const auto view = currentView(playerTransform());
        const auto cover = world_.transform(ObjectId::DisplayGlass);
        const auto visible = [&](Vec3 point) {
            const auto delta = Vec3{point.x - view.eye.x, point.y - view.eye.y, point.z - view.eye.z};
            const float depth = delta.x * view.forward.x + delta.y * view.forward.y + delta.z * view.forward.z;
            const float vertical = delta.x * view.up.x + delta.y * view.up.y + delta.z * view.up.z;
            const auto hit = collision_.castSegment(view.eye, point, CollisionMask::Sight);
            if (depth <= 0 || std::abs(vertical) >= depth / 1.73f || hit) {
                std::fprintf(stderr, "Console view: eye=(%.2f %.2f %.2f), cover Y=%.2f, depth=%.2f, vertical=%.2f, hit=%u\n",
                    view.eye.x, view.eye.y, view.eye.z, point.y, depth, vertical, hit ? static_cast<unsigned>(hit->object) : 0);
                return false;
            }
            return true;
        };
        require(visible({cover.center.x, cover.center.y + cover.halfSize.y - .02f, cover.center.z}) &&
                visible({cover.center.x, cover.center.y - cover.halfSize.y + .02f, cover.center.z}),
                "case cover is clipped or blocked from the console camera");
    };
    verifyCoverView();
    advance(fixedStep, use);
    for (int i = 0; i < 36; ++i) advance(fixedStep, {});
    require(caseOpen_ && caseLiftProgress_ > 0 && caseLiftProgress_ < 1 &&
            world_.transform(ObjectId::DisplayGlass).center.y > initialCover.center.y,
            "the observation console did not start a real lift");
    verifyCoverView();
    for (int i = 0; i < 38; ++i) advance(fixedStep, {});
    require(caseLiftProgress_ == 1 && !canCollectExhibit(), "lift did not finish or exhibit reachable from observation room");
    verifyCoverView();
    advance(fixedStep, reset);
    require(!caseOpen_ && world_.transform(ObjectId::DisplayGlass).center.y == initialCover.center.y,
            "restart did not lower the display cover");

    const auto regional = [](const SceneLights& lights, std::uint32_t id) -> const SceneLight& {
        const auto found = std::find_if(lights.begin(), lights.end(),
            [id](const SceneLight& light) { return light.id == id; });
        if (found == lights.end()) throw std::runtime_error("M27b: expected regional lamp slot");
        return *found;
    };
    constexpr std::uint32_t workLight = 311;
    const auto initialLights = activeLights();
    require(!regional(initialLights, 310).breakableFixture, "the gate light became breakable");
    const Vec3 throwPosition{35.25f, 0, -30.6f};
    place(throwPosition);
    const auto intact = regional(activeLights(), workLight);
    require(intact.enabled && intact.breakableFixture && !intact.broken, "work light started without an intact bulb");
    const auto bulb = *intact.breakableFixture;
    const auto target = world_.transform(bulb).center;
    const float dx = target.x - throwPosition.x, dz = target.z - throwPosition.z;
    camera_.face(std::atan2(dx, -dz));
    InputActions aim;
    aim.togglePerspective = true;
    aim.lookY = (-std::atan2(target.y - 1.3f, std::hypot(dx, dz)) - .22f) / .003f;
    advance(fixedStep, aim);
    require(aimedLamp().has_value(), "first-person reticle cannot acquire the work light");
    const auto litScene = snap();
    const auto pose = playerTransform();
    const auto lit = sampleCpuExposure(litScene.lights, collision_, pose);
    require(renderer_.captureLightProbes(litScene, &pose, 1), "could not submit intact work-light probes");

    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto captureLamp = [&](const char* filename) {
        drawFrame(width, height);
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
        glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());
        saveFrame(filename, width, height, pixels);
        return pixels;
    };
    const auto beforeLamp = captureLamp("m27b-work-light-before.bmp");
    advance(fixedStep, bell);
    require(regional(activeLights(), workLight).enabled, "light broke before the bell hit it");
    for (int i = 0; i < 90 && regional(activeLights(), workLight).enabled; ++i) advance(fixedStep, {});
    const auto broken = regional(activeLights(), workLight);
    require(!broken.enabled && broken.broken && !aimedLamp() && !world_.breakLight(bulb),
            "bell did not leave a persistently broken work light");
    require(!world_.lampBroken() && world_.light().enabled, "breaking the work light changed the gallery spotlight");
    require(guards_[2].id() == 102 && guards_[2].investigatingDecoy() &&
            std::any_of(particles_.active().begin(), particles_.active().end(),
                [](const EventParticle& particle) { return particle.kind == ParticleKind::Glass; }),
            "shattering did not alert G102 or emit glass");

    const auto darkScene = snap();
    glFinish();
    require(!renderer_.pollLightProbes(darkScene), "old work-light probes survived the break");
    const auto dark = sampleCpuExposure(darkScene.lights, collision_, pose);
    require(lit.total() > dark.total() + .15f, "breaking the work light did not darken the crossing");
    require(renderer_.captureLightProbes(darkScene, &pose, 1), "could not submit broken work-light probes");
    glFinish();
    const auto darkGpu = renderer_.pollLightProbes(snap());
    require(darkGpu && std::abs(darkGpu->exposures[0].total() - dark.total()) < .06f,
            "GPU and CPU disagree after the work light broke");
    captureLamp("m27b-work-light-shatter.bmp");
    for (int i = 0; i < 155; ++i) advance(fixedStep, {});
    const auto afterLamp = captureLamp("m27b-work-light-after.bmp");
    int darkened = 0;
    for (std::size_t i = 0; i < beforeLamp.size(); i += 4)
        if (beforeLamp[i + 1] > afterLamp[i + 1] + 20) ++darkened;
    require(darkened > 100, "work light stayed visibly lit after the break");
    place({12, 0, -17});
    place(throwPosition);
    require(regional(activeLights(), workLight).broken, "crossing regions restored the work light");
    advance(fixedStep, reset);
    place(throwPosition);
    require(regional(activeLights(), workLight).enabled && !regional(activeLights(), workLight).broken,
            "restart did not restore the work light");
    std::printf("M27b observation and work light passed: exposure %.3f -> %.3f, %d darkened pixels\n",
                lit.total(), dark.total(), darkened);
}

void Application::verifyMilestone2() {
    GLFWwindow* window = window_.handle();
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);

    InputActions forward;
    forward.forward = 1.0f;
    for (const int frameRate : {30, 60, 144}) {
        player_ = {};
        accumulator_ = 0.0;
        for (int frame = 0; frame < frameRate; ++frame) {
            advance(1.0 / frameRate, forward);
            drawFrame(width, height, false);
            glfwSwapBuffers(window);
        }
        const Vec3 position = player_.position();
        if (std::abs(position.x) > 0.001f || std::abs(position.z + 3.0f) > 0.001f) {
            throw std::runtime_error("Fixed step test failed: expected 3 meters forward in one second");
        }
        std::printf("%d Hz frame schedule: %.3f m in one simulated second\n", frameRate, -position.z);
    }

    player_ = {};
    accumulator_ = 0.0;
    InputActions turnAndMove = forward;
    turnAndMove.lookX = 500.0f;
    advance(fixedStep, turnAndMove);
    const Vec3 turnedPosition = player_.position();
    if (std::abs(turnedPosition.x - 0.05f) > 0.001f || std::abs(turnedPosition.z) > 0.005f) {
        throw std::runtime_error("Camera test failed: forward movement did not follow the orbit");
    }
    drawFrame(width, height, false);
    renderer_.verifyPlayerCentered(width, height);

    const double originalAspect = static_cast<double>(width) / height;
    drawTestCube(width, height);
    renderer_.verifySquareProjection(width, height);
    glfwSetWindowSize(window, 540, 720);
    glfwPollEvents();
    glfwGetFramebufferSize(window, &width, &height);
    if (width <= 0 || height <= 0 || std::abs(static_cast<double>(width) / height - originalAspect) < 0.1) {
        throw std::runtime_error("Resize test failed: framebuffer aspect did not change");
    }
    drawTestCube(width, height);
    renderer_.verifySquareProjection(width, height);

    InputActions perspective;
    perspective.togglePerspective = true;
    advance(fixedStep, perspective);
    const auto standing = currentView(playerTransform());
    InputActions crouch;
    crouch.crouch = true;
    crouch.lookY = -250.0f;
    advance(fixedStep, crouch);
    const auto crouched = currentView(playerTransform());
    advance(fixedStep, perspective);
    const auto follow = currentView(playerTransform());
    if (!standing.hidePlayer || !crouched.hidePlayer || follow.hidePlayer ||
        std::abs(standing.eye.y - crouched.eye.y - 0.6f) > 0.001f ||
        crouched.forward.y <= 0.0f || std::abs(standing.right.x - follow.right.x) > 0.001f ||
        std::abs(standing.right.z - follow.right.z) > 0.001f) {
        throw std::runtime_error("Camera test failed: perspective switch did not preserve heading or crouched eye height");
    }
}

void Application::verifyMilestone3() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const CameraView view{{0.0f, 0.55f, 4.0f}, {1.0f, 0.0f, 0.0f},
                          {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}};
    // Sample near each crate center at the same height, above the ground.
    const int offset = static_cast<int>(height * 0.28f);
    const int left = width / 2 - offset;
    const int right = width / 2 + offset;
    const auto crateIn = [](const SceneSnapshot& scene) -> const SceneBox& {
        const auto found = std::find_if(scene.boxes.begin(), scene.boxes.end(), [](const SceneBox& box) {
            return box.id == ObjectId::Crate;
        });
        if (found == scene.boxes.end()) {
            throw std::runtime_error("Scene test failed: snapshot lost the crate ID");
        }
        return *found;
    };
    const auto verifyPixels = [&](const SceneSnapshot& scene, int occupiedX, int vacantX) {
        renderer_.beginFrame(width, height, view);
        renderer_.drawOpaqueScene(scene);
        renderer_.verifyCratePixels(occupiedX, vacantX, height / 2, crateIn(scene).brightness);
    };

    const SceneSnapshot initial = world_.snapshot();
    verifyPixels(initial, left, right);

    InputActions move;
    move.moveCrate = true;
    advance(fixedStep / 2.0, move);
    advance(fixedStep / 2.0, {});
    const SceneSnapshot moved = world_.snapshot();
    if (moved.frame != initial.frame + 1 || moved.generation != initial.generation ||
        crateIn(initial).transform.center.x != -2.2f || crateIn(moved).transform.center.x != 2.2f) {
        throw std::runtime_error("Scene test failed: crate move did not publish an independent snapshot");
    }
    verifyPixels(moved, right, left);

    Transform lamp = world_.transform(ObjectId::LampHead);
    lamp.center.y += 1.0f;
    world_.setTransform(ObjectId::LampHead, lamp);
    if (world_.snapshot().lights[0].position.y != lamp.center.y) {
        throw std::runtime_error("Scene test failed: light did not follow its source object");
    }

    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    const SceneSnapshot restored = world_.snapshot();
    if (restored.frame <= moved.frame || restored.generation != initial.generation + 1 ||
        crateIn(restored).transform.center.x != crateIn(initial).transform.center.x ||
        restored.lights[0].source != initial.lights[0].source ||
        restored.lights[0].position.y != initial.lights[0].position.y) {
        throw std::runtime_error("Scene test failed: reset did not restore the initial placement");
    }
    verifyPixels(restored, left, right);
    std::printf("Scene snapshots and pixels verified: crate left, right, then reset left\n");
}

void Application::verifyMilestone4() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    // The points are on the floor behind the two crate presets as seen from the lamp.
    const int offset = static_cast<int>(height * 0.268f);
    const auto sampleFloor = [&] {
        drawFrame(width, height);
        return std::array<int, 2>{readGreen(width / 2 - offset, height / 2),
                                  readGreen(width / 2 + offset, height / 2)};
    };

    InputActions fixedCamera;
    fixedCamera.toggleFixedCamera = true;
    advance(fixedStep, fixedCamera);
    const auto leftShadow = sampleFloor();

    InputActions move;
    move.moveCrate = true;
    advance(fixedStep, move);
    const auto rightShadow = sampleFloor();

    InputActions depth;
    depth.toggleShadowDepth = true;
    advance(fixedStep, depth);
    drawFrame(width, height);
    const int enabledDepth = readGreen(width / 2, height / 2);

    InputActions light;
    light.toggleLight = true;
    advance(fixedStep, light);
    drawFrame(width, height);
    const int disabledDepth = readGreen(width / 2, height / 2);
    advance(fixedStep, depth);
    const auto ambient = sampleFloor();

    std::printf("Floor green channel (left/right): left shadow %d/%d, right shadow %d/%d, lamp off %d/%d\n",
                leftShadow[0], leftShadow[1], rightShadow[0], rightShadow[1], ambient[0], ambient[1]);
    if (std::abs(leftShadow[0] - ambient[0]) > 2 || std::abs(rightShadow[1] - ambient[1]) > 2 ||
        rightShadow[0] < ambient[0] + 8 || leftShadow[1] < ambient[1] + 8 ||
        std::abs(ambient[0] - ambient[1]) > 2) {
        throw std::runtime_error("Spotlight test failed: expected the floor shadow to move and direct light to vanish");
    }
    std::printf("Depth view center: lamp on %d, lamp off %d\n", enabledDepth, disabledDepth);
    if (enabledDepth < 32 || disabledDepth != 0) {
        throw std::runtime_error("Spotlight test failed: depth view did not show and clear the shadow map");
    }
}

void Application::verifyMilestone5() {
    constexpr std::array<Transform, 3> players{{
        {{-2.4f, 0.70f, -5.0f}, {0.34f, 0.70f, 0.29f}},
        {{ 0.0f, 0.70f, -5.0f}, {0.34f, 0.70f, 0.29f}},
        {{ 2.4f, 0.70f, -5.0f}, {0.34f, 0.70f, 0.29f}}
    }};
    world_.setTransform(ObjectId::LampHead, {{0.0f, 3.5f, 0.0f}, {0.32f, 0.18f, 0.38f}});
    world_.setTransform(ObjectId::Crate, {{0.0f, 1.075f, -2.5f}, {0.45f, 1.075f, 0.16f}});
    world_.setTransform(ObjectId::LampStand, {{1.2f, 1.5f, -2.5f}, {0.45f, 1.5f, 0.16f}});
    const auto capture = [&](const SceneSnapshot& scene) {
        if (!renderer_.captureLightProbes(scene, players.data(), static_cast<int>(players.size()))) {
            throw std::runtime_error("Light probe test failed: no free readback slot");
        }
    };

    auto scene = world_.snapshot();
    scene.lights[0].direction = {0.0f, -0.45f, -0.89f};
    capture(scene);
    if (renderer_.pollLightProbes(scene)) {
        throw std::runtime_error("Light probe test failed: returned a result for the submitting frame");
    }

    // Make the fence ready deterministically in the test. Gameplay polls without waiting.
    glFinish();
    const auto result = renderer_.pollLightProbes(world_.snapshot());
    if (!result || result->frame != scene.frame || result->generation != scene.generation ||
        result->latencyFrames != 1 || result->count != static_cast<int>(players.size())) {
        throw std::runtime_error("Light probe test failed: missing or mismatched readback");
    }

    const auto& lit = result->exposures[0];
    const auto& partial = result->exposures[1];
    const auto& dark = result->exposures[2];
    for (const auto& exposure : result->exposures) {
        std::printf("Frame %llu, scene %llu: head %.3f, torso %.3f, feet %.3f, total %.3f\n",
                    static_cast<unsigned long long>(result->frame),
                    static_cast<unsigned long long>(result->generation),
                    exposure.points[0], exposure.points[1], exposure.points[2], exposure.total());
    }
    const auto litPoint = [](float value) { return value > 0.03f && value <= 1.0f; };
    const auto darkPoint = [](float value) { return value >= 0.0f && value < 0.005f; };
    if (!std::all_of(lit.points.begin(), lit.points.end(), litPoint) ||
        !litPoint(partial.points[0]) || !darkPoint(partial.points[1]) || !darkPoint(partial.points[2]) ||
        !std::all_of(dark.points.begin(), dark.points.end(), darkPoint) ||
        !(lit.total() > partial.total() && partial.total() > dark.total())) {
        throw std::runtime_error("Light probe test failed: expected lit, partially covered and dark players");
    }

    capture(world_.snapshot());
    capture(world_.snapshot());
    glFinish();
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    const auto restarted = world_.snapshot();
    if (restarted.generation == scene.generation || renderer_.pollLightProbes(restarted)) {
        throw std::runtime_error("Light probe test failed: old readback survived scene reset");
    }
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    glFinish();
    drawFrame(width, height);
    const auto& comparison = playerExposure_.comparison();
    if (!comparison || comparison->gpu.generation != restarted.generation ||
        comparison->gpu.frame != restarted.frame + 1 || comparison->gpu.count != 1) {
        throw std::runtime_error("Light probe test failed: gameplay did not receive a new-scene result");
    }
    std::printf("Scene reset discarded both pending results; new result arrived after %llu frame\n",
                static_cast<unsigned long long>(comparison->gpu.latencyFrames));
}

void Application::verifyMilestone6() {
    world_.setTransform(ObjectId::ThinWall, {{0.0f, 1.4f, -1.0f}, {2.5f, 1.4f, 0.06f}});
    const auto capsule = player_.capsule();
    const float contactZ = -1.0f + 0.06f + capsule.radius;
    const Vec3 longSweep = collision_.moveCapsule(capsule, {0.0f, 0.0f, -8.0f});
    if (std::abs(longSweep.z - contactZ) > 0.005f) {
        throw std::runtime_error("Collision test failed: swept capsule crossed a thin wall");
    }

    InputActions movement;
    movement.forward = 1.0f;
    movement.sprint = true;
    for (int frame = 0; frame < 30; ++frame) {
        advance(fixedStep, movement);
    }
    const Vec3 stopped = player_.position();
    movement.strafe = 1.0f;
    for (int frame = 0; frame < 20; ++frame) {
        advance(fixedStep, movement);
    }
    const Vec3 slid = player_.position();
    if (std::abs(stopped.z - contactZ) > 0.005f || std::abs(slid.z - contactZ) > 0.005f ||
        slid.x < 1.0f || collision_.overlaps(player_.capsule())) {
        throw std::runtime_error("Collision test failed: sprint or diagonal wall slide");
    }

    ThirdPersonCamera wallCamera;
    wallCamera.orbit(1047.1976f, 0.0f);
    const Vec3 nearTarget{slid.x, 0.8f, slid.z};
    const Vec3 clearTarget{3.1f, 0.8f, slid.z};
    const auto cameraDistance = [&](Vec3 target) {
        const Vec3 eye = wallCamera.view(target, collision_).eye;
        return std::hypot(eye.x - target.x, eye.y - target.y, eye.z - target.z);
    };
    const float shortened = cameraDistance(nearTarget);
    const float unobstructed = cameraDistance(clearTarget);
    if (shortened <= 0.0f || shortened > 0.25f || std::abs(unobstructed - 5.5f) > 0.005f) {
        throw std::runtime_error("Collision test failed: follow camera did not shorten and recover");
    }
    std::printf("Thin wall: sprint stopped at z %.3f, slide continued to x %.3f; camera %.3f/%.3f m near/clear\n",
                stopped.z, slid.x, shortened, unobstructed);

    world_.reset();
    const Vec3 glassNear{4.4f, 1.25f, -3.8f};
    const Vec3 glassFar{4.4f, 1.25f, -5.8f};
    const auto glass = collision_.castSegment(glassNear, glassFar, CollisionMask::Solid);
    const auto glassCamera = collision_.castSegment(glassNear, glassFar, CollisionMask::Camera);
    const auto base = collision_.castSegment({4.4f, 0.35f, -3.8f}, {4.4f, 0.35f, -5.8f},
                                             CollisionMask::Light);
    if (!glass || glass->object != ObjectId::DisplayGlass || !glassCamera ||
        glassCamera->object != ObjectId::DisplayGlass ||
        collision_.castSegment(glassNear, glassFar, CollisionMask::Light | CollisionMask::Sight) ||
        !base || base->object != ObjectId::DisplayBase) {
        throw std::runtime_error("Collision test failed: display glass or base query mask");
    }

    world_.setTransform(ObjectId::LampHead, {{0.0f, 3.5f, 0.0f}, {0.32f, 0.18f, 0.38f}});
    const Transform blocker{{0.0f, 1.5f, -2.5f}, {0.7f, 1.5f, 0.16f}};
    const Transform testPlayer{{0.0f, 0.7f, -5.0f}, {0.26f, 0.70f, 0.22f}};
    const auto measureExposure = [&] {
        auto scene = world_.snapshot();
        scene.lights[0].direction = {0.0f, -0.45f, -0.89f};
        if (!renderer_.captureLightProbes(scene, &testPlayer, 1)) {
            throw std::runtime_error("Collision test failed: could not submit GPU light probes");
        }
        glFinish();
        const auto result = renderer_.pollLightProbes(world_.snapshot());
        if (!result || result->frame != scene.frame) {
            throw std::runtime_error("Collision test failed: missing GPU light probe readback");
        }
        return result->exposures.front().total();
    };
    const Transform initialGlass = world_.transform(ObjectId::DisplayGlass);
    world_.setTransform(ObjectId::DisplayGlass, blocker);
    const float throughGlass = measureExposure();
    world_.setTransform(ObjectId::DisplayGlass, initialGlass);
    world_.setTransform(ObjectId::DisplayBase, blocker);
    const float throughBase = measureExposure();
    if (throughGlass < 0.10f || throughBase > 0.005f) {
        throw std::runtime_error("Collision test failed: GPU shadow masks disagree with light ray masks");
    }
    std::printf("Glass/base GPU exposure at the same blocker position: %.3f/%.3f\n",
                throughGlass, throughBase);
}

void Application::verifyMilestone7() {
    constexpr Transform player{{0.0f, 0.70f, -5.0f}, {0.26f, 0.70f, 0.22f}};
    constexpr Transform lamp{{0.0f, 3.5f, 0.0f}, {0.32f, 0.18f, 0.38f}};
    Transform blocker{{2.5f, 1.5f, -2.5f}, {0.70f, 1.5f, 0.16f}};
    const auto snapshot = [&] {
        auto scene = world_.snapshot();
        scene.lights[0].direction = {0.0f, -0.45f, -0.89f};
        return scene;
    };
    const auto submit = [&](const SceneSnapshot& scene) {
        if (!renderer_.captureLightProbes(scene, &player, 1)) {
            throw std::runtime_error("M7 test failed: could not submit probes");
        }
        glFinish();
    };
    const auto compare = [&] {
        world_.setTransform(ObjectId::DisplayBase, blocker);
        const auto sampled = snapshot();
        playerExposure_.update(sampled, player, std::nullopt);
        submit(sampled);
        const auto next = snapshot();
        playerExposure_.update(next, player, renderer_.pollLightProbes(next));
        const auto& pair = playerExposure_.comparison();
        if (!pair || pair->gpu.frame != sampled.frame || pair->gpu.generation != sampled.generation ||
            !playerExposure_.usesGpu()) {
            throw std::runtime_error("M7 test failed: CPU and GPU samples did not match by frame");
        }
        return *pair;
    };
    const auto log = [](const char* label, const ExposureComparison& pair) {
        const auto& gpu = pair.gpu.exposures.front();
        const auto& cpu = pair.cpu;
        std::printf("%s frame %llu scene %llu delay %llu: CPU %.3f/%.3f/%.3f = %.3f; GPU %.3f/%.3f/%.3f = %.3f\n",
                    label, static_cast<unsigned long long>(pair.gpu.frame),
                    static_cast<unsigned long long>(pair.gpu.generation),
                    static_cast<unsigned long long>(pair.gpu.latencyFrames),
                    cpu.points[0], cpu.points[1], cpu.points[2], cpu.total(),
                    gpu.points[0], gpu.points[1], gpu.points[2], gpu.total());
    };

    world_.setTransform(ObjectId::LampHead, lamp);
    const auto bright = compare();
    blocker.center.x = 0.0f;
    const auto dark = compare();
    blocker.center.x = blocker.halfSize.x;
    const auto edge = compare();
    log("Bright", bright);
    log("Dark", dark);
    log("Penumbra", edge);
    const auto& brightGpu = bright.gpu.exposures.front();
    const auto& darkGpu = dark.gpu.exposures.front();
    const auto& edgeGpu = edge.gpu.exposures.front();
    for (std::size_t i = 0; i < brightGpu.points.size(); ++i) {
        if (!(bright.cpu.points[i] > 0.10f &&
              std::abs(bright.cpu.points[i] - brightGpu.points[i]) < 0.005f &&
              dark.cpu.points[i] == 0.0f && darkGpu.points[i] < 0.005f)) {
            throw std::runtime_error("M7 test failed: bright or dark CPU/GPU mismatch");
        }
    }
    if (!(edgeGpu.total() > darkGpu.total() + 0.01f &&
          edgeGpu.total() < brightGpu.total() - 0.01f &&
          std::abs(edge.cpu.total() - edgeGpu.total()) > 0.01f)) {
        throw std::runtime_error("M7 test failed: expected fractional GPU visibility at the shadow edge");
    }

    // Withhold a real completed readback across frames to simulate a slow GPU.
    blocker.center.x = 2.5f;
    const auto fresh = compare();
    const auto delayed = snapshot();
    playerExposure_.update(delayed, player, std::nullopt);
    if (!playerExposure_.usesGpu() || delayed.frame - fresh.gpu.frame != 2) {
        throw std::runtime_error("M7 test failed: GPU sample must remain valid for two frames");
    }
    submit(delayed);
    Transform distantLamp = lamp;
    distantLamp.center.x = 50.0f;
    world_.setTransform(ObjectId::LampHead, distantLamp);
    playerExposure_.update(snapshot(), player, std::nullopt);
    if (playerExposure_.usesGpu() || playerExposure_.selected().total() != 0.0f) {
        throw std::runtime_error("M7 test failed: timeout did not use the current CPU result");
    }
    world_.setTransform(ObjectId::LampHead, lamp);
    playerExposure_.update(snapshot(), player, std::nullopt);
    const float restored = playerExposure_.selected().total();
    if (playerExposure_.usesGpu() || restored < 0.10f) {
        throw std::runtime_error("M7 test failed: CPU input did not respond to the lamp position");
    }
    world_.setTransform(ObjectId::LampHead, distantLamp);
    const auto lateFrame = snapshot();
    playerExposure_.update(lateFrame, player, renderer_.pollLightProbes(lateFrame));
    const auto late = playerExposure_.comparison();
    if (playerExposure_.usesGpu() || playerExposure_.selected().total() != 0.0f ||
        !late || late->gpu.frame != delayed.frame || late->gpu.latencyFrames != 3 ||
        std::abs(late->cpu.total() - restored) > 0.005f) {
        throw std::runtime_error("M7 test failed: late readback was not aligned or replaced the current input");
    }
    world_.setTransform(ObjectId::LampHead, lamp);
    compare();
    std::printf("Timeout used CPU as the lamp moved: 0.000 -> %.3f -> 0.000; fresh GPU recovered\n", restored);
}

void Application::verifyMilestone8() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto step = [&](float x, float forward, int frames) {
        InputActions move;
        move.strafe = x;
        move.forward = forward;
        for (int i = 0; i < frames; ++i) {
            advance(fixedStep, move);
        }
    };
    InputActions topDown;
    topDown.toggleFixedCamera = true;
    InputActions interact;
    interact.interact = true;
    InputActions reset;
    reset.resetScene = true;
    const auto sampleLane = [&] {
        drawFrame(width, height);
        const float pixelsPerMeter = height * 1.73f / 20.0f;
        const int x = width / 2 + static_cast<int>(-1.915f * pixelsPerMeter);
        return std::array<int, 3>{
            readGreen(x, height / 2 + static_cast<int>((-2.0f + 1.78f) * pixelsPerMeter)),
            readGreen(x, height / 2 + static_cast<int>((-2.0f + 1.55f) * pixelsPerMeter)),
            readGreen(x, height / 2 + static_cast<int>((-2.0f + 1.32f) * pixelsPerMeter))
        };
    };
    advance(fixedStep, topDown);
    const auto initial = sampleLane();
    InputActions light;
    light.toggleLight = true;
    advance(fixedStep, light);
    const auto ambient = sampleLane();
    advance(fixedStep, light);
    advance(fixedStep, interact);
    if (grab_.held()) {
        throw std::runtime_error("M8 test failed: grabbed an object out of reach");
    }

    step(-1.0f, 0.0f, 44);
    step(0.0f, 1.0f, 38);
    const Vec3 beforePush = player_.position();
    const float crateStart = world_.transform(ObjectId::Crate).center.x;
    advance(fixedStep / 2.0, interact);
    advance(fixedStep / 2.0, {});
    if (grab_.held() != ObjectId::Crate) {
        throw std::runtime_error("M8 test failed: could not grab crate");
    }
    step(1.0f, 0.0f, 45);
    const Vec3 stopped = player_.position();
    const float crateStop = world_.transform(ObjectId::Crate).center.x;
    step(1.0f, 0.0f, 15);
    if (std::abs(crateStop + 1.401f) > 0.005f ||
        std::abs((stopped.x - beforePush.x) - (crateStop - crateStart)) > 0.001f ||
        std::abs(stopped.z - beforePush.z) > 0.001f ||
        player_.position().x != stopped.x || world_.transform(ObjectId::Crate).center.x != crateStop) {
        throw std::runtime_error("M8 test failed: crate and player did not stop together");
    }
    step(-1.0f, 0.0f, 10);
    const float pulled = world_.transform(ObjectId::Crate).center.x;
    if (pulled > crateStop - 0.25f ||
        std::abs((player_.position().x - stopped.x) - (pulled - crateStop)) > 0.001f) {
        throw std::runtime_error("M8 test failed: could not pull the crate away from the stop");
    }
    step(1.0f, 0.0f, 15);
    advance(fixedStep, interact);
    step(0.0f, -1.0f, 30);
    if (grab_.held() || player_.position().z < stopped.z + 1.0f ||
        std::abs(world_.transform(ObjectId::Crate).center.x - crateStop) > 0.001f) {
        throw std::runtime_error("M8 test failed: player could not move freely after release");
    }
    const auto crateLane = sampleLane();

    advance(fixedStep, reset);
    advance(fixedStep, topDown);
    step(0.0f, 1.0f, 87);
    const Vec3 beforeLamp = player_.position();
    advance(fixedStep, interact);
    if (grab_.held() != ObjectId::LampStand) {
        throw std::runtime_error("M8 test failed: could not grab lamp stand");
    }
    step(-1.0f, 0.0f, 125);
    const float standX = world_.transform(ObjectId::LampStand).center.x;
    if (std::abs(standX + 3.2f) > 0.001f ||
        std::abs(player_.position().x - beforeLamp.x - standX) > 0.001f ||
        std::abs(world_.snapshot().lights[0].position.x - standX) > 0.001f ||
        world_.transform(ObjectId::Crate).center.x != crateStart) {
        throw std::runtime_error("M8 test failed: lamp stand, light and player did not move together");
    }
    const auto lampLane = sampleLane();
    for (std::size_t i = 0; i < initial.size(); ++i) {
        std::printf("Exit lane %zu green: initial %d, crate %d, lamp %d, ambient %d\n",
                    i + 1, initial[i], crateLane[i], lampLane[i], ambient[i]);
    }
    for (std::size_t i = 0; i < initial.size(); ++i) {
        if (initial[i] < ambient[i] + 8 || std::abs(crateLane[i] - ambient[i]) > 2 ||
            std::abs(lampLane[i] - ambient[i]) > 2) {
            throw std::runtime_error("M8 test failed: both routes must shade all marked exit lane samples");
        }
    }
    advance(fixedStep, reset);
    if (grab_.held() || world_.transform(ObjectId::Crate).center.x != crateStart ||
        world_.snapshot().lights[0].position.x != 0.0f) {
        throw std::runtime_error("M8 test failed: reset did not restore interaction state");
    }
    std::printf("Crate stopped at x %.3f with player at x %.3f; lamp rail ended at x %.3f\n",
                crateStop, stopped.x, standX);
}

void Application::verifyMilestone9() {
    const auto exhibition = world_.snapshot();
    const auto exhibitionCrate = world_.transform(ObjectId::Crate);
    const auto exhibitionLamp = world_.transform(ObjectId::LampHead);
    InputActions topDown;
    topDown.toggleFixedCamera = true;
    advance(fixedStep, topDown);
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    const int exhibitionFloor = readGreen(width / 3, height / 3);

    InputActions switchLevel;
    switchLevel.switchLevel = true;
    advance(fixedStep, switchLevel);
    const auto courtyard = world_.snapshot();
    if (levelName_ != "courtyard" || courtyard.generation != exhibition.generation + 1 ||
        courtyard.boxes.size() == exhibition.boxes.size() || player_.position().z != 2.0f ||
        world_.transform(ObjectId::Crate).center.x != 1.8f ||
        world_.definition().objective != static_cast<ObjectId>(15) || world_.definition().guards.empty()) {
        throw std::runtime_error("M9 test failed: courtyard data did not replace the exhibition");
    }
    advance(fixedStep, topDown);
    drawFrame(width, height);
    if (readGreen(width / 3, height / 3) == exhibitionFloor) {
        throw std::runtime_error("M9 test failed: courtyard did not render its own floor");
    }
    const auto crateHit = collision_.castSegment({1.8f, 0.55f, -2.7f}, {1.8f, 0.55f, -4.7f},
                                                 CollisionMask::Solid);
    if (!crateHit || crateHit->object != ObjectId::Crate) {
        throw std::runtime_error("M9 test failed: courtyard collider was not installed");
    }

    advance(fixedStep, switchLevel);
    auto crate = exhibitionCrate;
    auto lamp = exhibitionLamp;
    crate.center.x += 1.0f;
    lamp.center.x -= 2.0f;
    world_.setTransform(ObjectId::Crate, crate);
    world_.setTransform(ObjectId::LampHead, lamp);
    world_.toggleLight();
    const auto modified = world_.snapshot();
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    const auto restored = world_.snapshot();
    if (levelName_ != "exhibition" || restored.generation != modified.generation + 1 ||
        world_.transform(ObjectId::Crate).center.x != exhibitionCrate.center.x ||
        restored.lights[0].position.x != exhibitionLamp.center.x || !restored.lights[0].enabled ||
        player_.position().z != 0.0f || world_.definition().objective != ObjectId::DisplayBase) {
        throw std::runtime_error("M9 test failed: reload did not restore exhibition state");
    }
    std::printf("Loaded and rendered exhibition and courtyard; reload restored the lamp and crate\n");
}

void Application::verifyMilestone10() {
    InputActions setup;
    setup.switchLevel = true;
    setup.holdPatrol = true;
    advance(fixedStep, setup);
    if (guards_.size() != 1 || guards_.front().position().z != -4.0f) {
        throw std::runtime_error("M10 test failed: courtyard guard was not initialized");
    }
    const Transform player{{0.0f, 0.7f, -1.0f}, {0.26f, 0.7f, 0.22f}};
    const auto& route = world_.definition().guards.front();
    GuardAI a(route);
    GuardAI b(route);
    bool moved = false;
    for (int i = 0; i < 240; ++i) {
        a.step(static_cast<float>(fixedStep), player, 0.0f, collision_, false);
        b.step(static_cast<float>(fixedStep), player, 0.0f, collision_, false);
        const auto p = a.position();
        if (p.z < -4.001f || p.z > -2.799f || p.z != b.position().z || a.yaw() != b.yaw()) {
            throw std::runtime_error("M10 test failed: patrol replay or waypoint bounds");
        }
        moved = moved || p.z > -3.5f;
    }
    if (!moved || std::abs(a.position().z - b.position().z) > 0.001f) {
        throw std::runtime_error("M10 test failed: guard did not follow route");
    }

    SceneBoxes blocked = world_.boxes();
    blocked.push_back({ObjectId::ThinWall, {{0.0f, 1.0f, -2.5f}, {1.0f, 1.0f, 0.06f}}, 1.0f});
    GuardAI occluded(route);
    occluded.step(static_cast<float>(fixedStep), player, 1.0f, CollisionWorld(blocked), true);
    Transform behind = player;
    behind.center.z = -5.0f;
    GuardAI rear(route);
    rear.step(static_cast<float>(fixedStep), behind, 1.0f, collision_, true);
    if (occluded.seesPlayer() || rear.seesPlayer() || occluded.alert() != 0.0f || rear.alert() != 0.0f) {
        throw std::runtime_error("M10 test failed: guard saw through a wall or outside its cone");
    }

    InputActions forward;
    forward.forward = 1.0f;
    for (int i = 0; i < 60; ++i) {
        advance(fixedStep, forward);
    }
    for (int i = 0; i < 300; ++i) {
        advance(fixedStep, {});
    }
    if (!guards_.front().detected() || guards_.front().alert() != 1.0f) {
        throw std::runtime_error("M10 test failed: lit player did not trigger detection");
    }
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    if (guards_.front().detected() || guards_.front().alert() != 0.0f ||
        guards_.front().position().z != -4.0f) {
        throw std::runtime_error("M10 test failed: reload did not reset guard");
    }
    InputActions dark;
    dark.toggleLight = true;
    advance(fixedStep, dark);
    for (int i = 0; i < 60; ++i) {
        advance(fixedStep, forward);
    }
    for (int i = 0; i < 300; ++i) {
        advance(fixedStep, {});
    }
    if (guards_.front().seesPlayer() || guards_.front().alert() != 0.0f) {
        throw std::runtime_error("M10 test failed: dark player was seen from three meters");
    }

    for (int i = 0; i < 30; ++i) {
        advance(fixedStep, forward);
    }
    for (int i = 0; i < 60; ++i) {
        advance(fixedStep, {});
    }
    const float nearDarkAlert = guards_.front().alert();
    if (!guards_.front().seesPlayer() || nearDarkAlert < 0.25f || guards_.front().detected()) {
        throw std::runtime_error("M10 test failed: guard did not gain alert at close range with the lamp off");
    }
    InputActions back;
    back.forward = -1.0f;
    for (int i = 0; i < 30; ++i) {
        advance(fixedStep, back);
    }
    for (int i = 0; i < 120; ++i) {
        advance(fixedStep, {});
    }
    if (guards_.front().seesPlayer() || guards_.front().alert() != 0.0f) {
        throw std::runtime_error("M10 test failed: alert did not decay after leaving dark detection range");
    }

    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    InputActions topDown;
    topDown.toggleFixedCamera = true;
    advance(fixedStep, topDown);
    drawFrame(width, height);
    const int guardY = height / 2 + static_cast<int>(height * 1.73f / (10.0f - 1.70f));
    const int guardGreen = readGreen(width / 2, guardY);
    if (guardGreen < 115 || guardGreen > 160) {
        throw std::runtime_error("M10 test failed: guard missing in rendered courtyard");
    }
    std::printf("Patrol replay matched; lit alert 100%%; rear and occluded alert 0%%; reload cleared detection\n");
    std::printf("Lamp off: alert 0%% at 3 m, %.1f%% at 1.5 m, then 0%% after retreat\n",
                nearDarkAlert * 100.0f);
}

void Application::verifyMilestone11() {
    InputActions courtyard;
    courtyard.switchLevel = true;
    advance(fixedStep, courtyard);
    InputActions reset;
    reset.resetScene = true;
    InputActions light;
    light.toggleLight = true;
    InputActions forward;
    forward.forward = 1.0f;
    forward.crouch = true;
    advance(fixedStep, light);
    for (int i = 0; i < 30; ++i) {
        advance(fixedStep, forward);
    }
    if (guards_.front().activity() != GuardActivity::Patrol) {
        throw std::runtime_error("M11 test failed: distant crouch steps interrupted patrol");
    }

    advance(fixedStep, reset);
    advance(fixedStep, light);
    forward.crouch = false;
    forward.sprint = true;
    for (int i = 0; i < 12; ++i) {
        advance(fixedStep, forward);
    }
    const Vec3 listener = guards_.front().position();
    const Vec3 runner = player_.position();
    if (guards_.front().activity() != GuardActivity::Investigate || guards_.front().alert() != 0.0f ||
        std::hypot(listener.x - runner.x, listener.z - runner.z) <= 4.0f) {
        throw std::runtime_error("M11 test failed: sprint did not trigger sound-only investigation");
    }

    advance(fixedStep, reset);
    InputActions topDown;
    topDown.toggleFixedCamera = true;
    topDown.toggleLight = true;
    advance(fixedStep, topDown);
    InputActions strafe;
    strafe.strafe = 1.0f;
    for (int i = 0; i < 24; ++i) {
        advance(fixedStep, strafe);
    }
    InputActions decoy;
    decoy.throwDecoy = true;
    advance(fixedStep / 2.0, decoy);
    advance(fixedStep / 2.0, {});
    if (!noises_.decoyPosition() || guards_.front().activity() != GuardActivity::Patrol) {
        throw std::runtime_error("M11 test failed: decoy should fly before emitting sound");
    }
    const float launchPitch = noises_.decoyPose()->pitch;
    advance(fixedStep, {});
    if (!noises_.decoyPose() || noises_.decoyPose()->pitch == launchPitch)
        throw std::runtime_error("M11 test failed: airborne bell did not rotate");
    for (int i = 0; i < 60 && guards_.front().activity() == GuardActivity::Patrol; ++i) {
        advance(fixedStep, {});
    }
    const auto landing = noises_.decoyPosition();
    if (!landing || std::abs(landing->y) > 0.01f || guards_.front().activity() != GuardActivity::Investigate) {
        throw std::runtime_error("M11 test failed: guard did not react to decoy landing");
    }

    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    const float pixelScale = height * 1.73f / (2.0f * (10.0f - landing->y - 0.18f));
    const int px = width / 2 + static_cast<int>(landing->x * pixelScale);
    const int py = height / 2 + static_cast<int>((-2.0f - landing->z) * pixelScale);
    std::array<unsigned char, 20 * 20 * 4> visible{}, background{};
    glReadPixels(px-10, py-10, 20, 20, GL_RGBA, GL_UNSIGNED_BYTE, visible.data());
    const auto savedNoises = noises_;
    noises_ = {};
    drawFrame(width,height);
    glReadPixels(px-10, py-10, 20, 20, GL_RGBA, GL_UNSIGNED_BYTE, background.data());
    noises_ = savedNoises;
    int bellPixels = 0;
    for (std::size_t i=0; i<visible.size(); i+=4)
        if (std::abs(visible[i]-background[i]) + std::abs(visible[i+1]-background[i+1]) > 12) ++bellPixels;
    if (bellPixels < 12) throw std::runtime_error("M11 test failed: bell missing at the sound source");
    for (int i = 0; i < 150 && guards_.front().activity() == GuardActivity::Investigate; ++i) {
        advance(fixedStep, {});
    }
    const Vec3 search = guards_.front().position();
    const float arrival = std::hypot(search.x - landing->x, search.z - landing->z);
    if (guards_.front().activity() != GuardActivity::Search || arrival > 0.32f) {
        throw std::runtime_error("M11 test failed: guard did not reach the decoy");
    }
    for (int i = 0; i < 170; ++i) {
        advance(fixedStep, {});
    }
    if (guards_.front().activity() != GuardActivity::Search) {
        throw std::runtime_error("M11 test failed: search ended before three seconds");
    }
    for (int i = 0; i < 160 && guards_.front().activity() != GuardActivity::Patrol; ++i) {
        advance(fixedStep, {});
    }
    if (guards_.front().activity() != GuardActivity::Patrol || guards_.front().alert() != 0.0f) {
        throw std::runtime_error("M11 test failed: guard did not resume patrol without visual contact");
    }
    advance(fixedStep, reset);
    if (noises_.decoyPosition() || guards_.front().activity() != GuardActivity::Patrol) {
        throw std::runtime_error("M11 test failed: reload did not clear noise state");
    }
    std::printf("Crouch passed quietly; sprint triggered investigation. Decoy reached within %.3f m; guard searched and returned with 0%% alert\n",
                arrival);
}

void Application::verifyMilestone12() {
    InputActions quit;
    quit.quit = true;
    InputActions confirm;
    confirm.confirm = true;
    InputActions pause;
    pause.pause = true;
    if (!shouldQuit(pause) || !shouldQuit(quit)) {
        throw std::runtime_error("M12 test failed: title did not accept quit shortcuts");
    }
    InputActions interact;
    interact.interact = true;
    InputActions reset;
    reset.resetScene = true;
    const auto walk = [&](float strafe, float forward, int steps, bool crouch = false) {
        InputActions actions;
        actions.strafe = strafe;
        actions.forward = forward;
        actions.crouch = crouch;
        for (int i = 0; i < steps; ++i) {
            advance(fixedStep, actions);
        }
    };
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    drawSessionPanel(width, height);
    std::vector<unsigned char> panelPixels(static_cast<std::size_t>(width) * 40 * 4);
    glReadPixels(0, height / 2, width, 40, GL_RGBA, GL_UNSIGNED_BYTE, panelPixels.data());
    std::size_t ink = 0;
    for (std::size_t i = 0; i < panelPixels.size(); i += 4) {
        ink += panelPixels[i] > 220 && panelPixels[i + 1] > 230 && panelPixels[i + 2] > 230;
    }
    walk(0.0f, 1.0f, 60);
    if (ink < 40 || session_.state() != SessionState::Title || session_.elapsed() != 0.0 ||
        player_.position().z != 0.0f) {
        throw std::runtime_error("M12 test failed: title did not render or simulated gameplay");
    }
    advance(fixedStep, confirm);
    if (shouldQuit(pause) || shouldQuit(quit)) {
        throw std::runtime_error("M12 test failed: play state accepted a menu quit shortcut");
    }
    advance(fixedStep, interact);
    if (session_.carrying()) {
        throw std::runtime_error("M12 test failed: collected an exhibit from spawn");
    }
    walk(-1.0f, 0.0f, 38);
    walk(0.0f, 1.0f, 31);
    if (!session_.missingExhibit() || !session_.playing()) {
        throw std::runtime_error("M12 test failed: exit did not require the exhibit");
    }

    advance(fixedStep, pause);
    if (!shouldQuit(quit) || shouldQuit(pause)) {
        throw std::runtime_error("M12 test failed: pause menu quit or resume shortcut");
    }
    const auto pausedTime = session_.elapsed();
    const auto pausedPlayer = player_.position();
    const auto pausedGuard = guards_.front().position();
    const auto pausedAlert = guards_.front().alert();
    walk(1.0f, 0.0f, 120);
    if (session_.state() != SessionState::Paused || session_.elapsed() != pausedTime ||
        player_.position().x != pausedPlayer.x || guards_.front().position().x != pausedGuard.x ||
        guards_.front().alert() != pausedAlert) {
        throw std::runtime_error("M12 test failed: pause advanced the simulation");
    }
    advance(fixedStep, pause);
    walk(0.0f, -1.0f, 31);
    walk(1.0f, 0.0f, 126);
    walk(0.0f, 1.0f, 140, true);
    advance(fixedStep, interact);
    if (!session_.carrying() || !session_.playing() || session_.missingExhibit()) {
        throw std::runtime_error("M12 test failed: could not take the exhibit in the exhibition");
    }
    walk(0.0f, -1.0f, 140, true);
    walk(-1.0f, 0.0f, 126);
    walk(0.0f, 1.0f, 31);
    const auto finishTime = session_.elapsed();
    walk(0.0f, 1.0f, 60);
    if (session_.state() != SessionState::Escaped || session_.elapsed() != finishTime || !shouldQuit(quit)) {
        throw std::runtime_error("M12 test failed: exit did not settle exactly once");
    }

    const auto verifyReset = [&] {
        if (!session_.playing() || session_.carrying() || session_.elapsed() != 0.0 || session_.alerts() != 0 ||
            session_.missingExhibit() || session_.detectedBy() || grab_.held() || noises_.decoyPosition() ||
            guards_.front().alert() != 0.0f || guards_.front().detected()) {
            throw std::runtime_error("M12 test failed: restart leaked previous run state");
        }
    };
    advance(fixedStep, confirm);
    verifyReset();
    InputActions courtyard;
    courtyard.switchLevel = true;
    courtyard.holdPatrol = true;
    advance(fixedStep, courtyard);
    walk(0.0f, 1.0f, 60);
    walk(0.0f, 0.0f, 300);
    if (session_.state() != SessionState::Failed || !session_.detectedBy() ||
        session_.detectedBy()->kind != DetectionKind::Guard || session_.detectedBy()->id != 101u || session_.alerts() != 1 ||
        !shouldQuit(quit)) {
        throw std::runtime_error("M12 test failed: detection did not record guard and alert");
    }
    advance(fixedStep, confirm);
    verifyReset();
    walk(0.0f, 1.0f, 30);
    advance(fixedStep, reset);
    verifyReset();

    GameSession simultaneous(false);
    simultaneous.collect();
    const auto& exit = world_.definition().exit;
    simultaneous.step(fixedStep, exit.center, exit, 1, DetectionSource{DetectionKind::Guard, 101u});
    if (simultaneous.state() != SessionState::Failed) {
        throw std::runtime_error("M12 test failed: extraction overrode detection on the same step");
    }
    std::printf("Title rendered; early exit blocked; pause froze state; exhibition escaped in %.2f s; "
                "detection and three restarts verified\n", finishTime);
}

void Application::verifyMilestone13() {
    const auto act = [&](const InputActions& actions) { advance(fixedStep, actions); };
    const auto walk = [&](float x, float forward, int ticks, bool crouch = false) {
        InputActions move;
        move.strafe = x;
        move.forward = forward;
        move.crouch = crouch;
        for (int i = 0; i < ticks; ++i) {
            act(move);
        }
    };
    InputActions start;
    start.confirm = true;
    InputActions reset;
    reset.resetScene = true;
    InputActions interact;
    interact.interact = true;
    InputActions top;
    top.toggleFixedCamera = true;
    InputActions diagnostic;
    diagnostic.toggleDebug = true;
    InputActions patrol;
    patrol.holdPatrol = true;
    InputActions tab;
    tab.guardView = true;
    const auto enterHall = [&] {
        const auto before = world_.snapshot();
        walk(0, 1, 136);
        if (player_.position().z > 5.3f || player_.position().z < 5.1f) {
            throw std::runtime_error("M13 test failed: could not enter vestibule");
        }
        visitCaseSwitchForTest();
        distractLookoutForTest();
        walk(1, 0, 67);
        act(interact);
        walk(0, 1, 104);
        const auto after = world_.snapshot();
        if (std::abs(player_.position().z) > 0.02f || std::abs(player_.position().x - 3.35f) > 0.02f ||
            levelName_ != "museum" || before.generation != after.generation || session_.elapsed() < 5.0) {
            throw std::runtime_error("M13 test failed: hall traversal changed session or hit a wall");
        }
    };
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto lane = [&] {
        drawFrame(width, height);
        const float scale = height * 1.73f / 20.0f;
        const int x = width / 2 + static_cast<int>(-1.915f * scale);
        return std::array<int, 3>{readGreen(x, height / 2 + static_cast<int>(-0.22f * scale)),
                                  readGreen(x, height / 2 + static_cast<int>(-0.45f * scale)),
                                  readGreen(x, height / 2 + static_cast<int>(-0.68f * scale))};
    };
    const auto guardSeesLane = [&] {
        const Transform crouched{{-1.915f, 0.40f, -1.55f}, {0.26f, 0.40f, 0.22f}};
        auto lights = world_.lights();
        GuardAI guard(world_.definition().guards.front());
        if (auto flashlight = guard.flashlight()) lights[2] = *flashlight;
        const float exposure = sampleCpuExposure(lights, collision_, crouched).total();
        guard.step(static_cast<float>(fixedStep), crouched, exposure, collision_, true);
        return guard.seesPlayer();
    };
    act(start);
    enterHall();
    act(patrol);
    act(top);
    const auto bright = lane();
    if (!guardSeesLane()) {
        throw std::runtime_error("M13 test failed: marked lane did not expose the player while lit");
    }
    walk(-1, 0, 111);
    walk(0, 1, 38, true);
    walk(0, 1, 38, true);
    if (grab_.target(world_, collision_, player_.position()) != ObjectId::Crate) {
        throw std::runtime_error("M13 test failed: crate prompt target missing");
    }
    act(interact);
    if (grab_.held() != ObjectId::Crate || sceneOverlay(world_.snapshot(), playerTransform()).markers.size() < 5) {
        throw std::runtime_error("M13 test failed: held crate arrows missing");
    }
    walk(1, 0, 45);
    act(interact);
    walk(0, -1, 38);
    const auto crateShade = lane();
    if (guardSeesLane()) {
        throw std::runtime_error("M13 test failed: crate shadow did not protect the crouched player");
    }
    act(patrol);
    act(top);
    walk(1, 0, 116);
    walk(0, 1, 140, true);
    act(interact);
    if (!session_.carrying()) {
        throw std::runtime_error("M13 test failed: could not collect the exhibit after crossing areas");
    }
    walk(-1, 0, 22);
    walk(0, 1, 103);
    act(interact);
    walk(-1, 0, 230);
    act(interact);
    walk(-1, 0, 22);
    if (session_.state() != SessionState::Escaped || showDebug_) {
        throw std::runtime_error("M13 test failed: continuous run did not escape with debugging hidden");
    }

    act(reset);
    enterHall();
    act(patrol);
    act(top);
    walk(-1, 0, 67);
    walk(0, 1, 174, true);
    act(interact);
    if (grab_.held() != ObjectId::LampStand) {
        throw std::runtime_error("M13 test failed: lamp stand could not be reached from the courtyard");
    }
    walk(-1, 0, 125);
    act(interact);
    walk(0, -1, 174, true);
    const auto lampShade = lane();
    for (std::size_t i = 0; i < bright.size(); ++i) {
        if (bright[i] < crateShade[i] + 8 || bright[i] < lampShade[i] + 8 ||
            std::abs(crateShade[i] - lampShade[i]) > 2) {
            throw std::runtime_error("M13 test failed: both routes must shade the marked lane");
        }
    }
    if (guardSeesLane()) {
        throw std::runtime_error("M13 test failed: redirected shadow did not protect the crouched player");
    }

    act(diagnostic);
    const auto overlays = sceneOverlay(world_.snapshot(), playerTransform());
    const float probeOffset = overlays.markers.at(1).center.y - overlays.markers.at(3).center.y;
    if (!showDebug_ || overlays.markers.size() < 25 || probeOffset < 0.1f) {
        throw std::runtime_error("M13 test failed: debug light, probes, or guard cone missing");
    }
    drawFrame(width, height);
    drawSessionPanel(width, height);
    const int debugX = width - 12 - 460 + 2;
    const int beforeDebug = readGreen(debugX, 28);
    drawDebugPanel(width, height);
    if (readGreen(debugX, 28) < beforeDebug + 30) {
        throw std::runtime_error("M13 test failed: F1 panel not visible at the bottom right");
    }
    const Vec3 position = player_.position();
    act(tab);
    drawFrame(width, height);
    walk(1, 0, 30);
    if (guardView_ != 0 || player_.position().x != position.x ||
        sceneOverlay(world_.snapshot(), playerTransform()).viewingGuard != guards_[0].id()) {
        throw std::runtime_error("M13 test failed: guard view did not preserve player position");
    }
    act(tab);
    if (guardView_ != 1) {
        throw std::runtime_error("M13 test failed: Tab skipped the courtyard guard");
    }
    act(tab);
    if (guardView_ != 2 || guards_[2].id() != 103) throw std::runtime_error("Lookout view missing");
    act(tab);
    if (guardView_ != 3 || guards_[3].id() != 102) {
        throw std::runtime_error("Workshop guard view missing");
    }
    act(tab);
    act(diagnostic);
    if (guardView_ || showDebug_) {
        throw std::runtime_error("M13 test failed: debug controls could not return to normal play");
    }
    std::printf("Single-session museum route escaped; lane green bright/crate/lamp %d/%d/%d; "
                "interaction markers, debug geometry and both guard views verified\n",
                bright[1], crateShade[1], lampShade[1]);
}

void Application::verifyMilestone14() {
    const auto column = world_.transform(world_.definition().switches.front().entity);
    const Capsule approach{{column.center.x,0,column.center.z + 1.0f}, 0.22f, 1.40f};
    const auto stopped = collision_.moveCapsule(approach, {0,0,-1.0f});
    if (stopped.z < column.center.z + column.halfSize.z + approach.radius - 0.01f)
        throw std::runtime_error("M14 switch pedestal did not stop the player capsule");
    const auto act = [&](const InputActions& actions) { advance(fixedStep, actions); };
    const auto walk = [&](float x, float forward, int ticks, bool sprint = false) {
        InputActions move;
        move.strafe = x;
        move.forward = forward;
        move.sprint = sprint;
        for (int i = 0; i < ticks; ++i) {
            act(move);
        }
    };
    InputActions start;
    start.confirm = true;
    InputActions reset;
    reset.resetScene = true;
    InputActions interact;
    interact.interact = true;
    InputActions pause;
    pause.pause = true;
    InputActions debug;
    debug.toggleDebug = true;
    const auto toSwitch = [&] {
        walk(0, 1, 136);
        visitCaseSwitchForTest();
        distractLookoutForTest();
        walk(1, 0, 67);
        if (!switchTarget() || !monitors_.front().active()) {
            throw std::runtime_error("M14 test failed: cannot reach a safe, active vestibule switch");
        }
    };
    const auto failedBy = [&](std::uint32_t id) {
        const auto detector = session_.detectedBy();
        return session_.state() == SessionState::Failed && detector &&
               detector->kind == DetectionKind::Monitor && detector->id == id;
    };
    act(start);
    toSwitch();
    walk(0, 1, 104);
    if (!failedBy(200)) {
        throw std::runtime_error("M14 test failed: vestibule monitor did not independently detect the player");
    }
    act(reset);
    toSwitch();
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    renderer_.setPostProcessing(true);
    renderer_.setMuseumArt(true);
    InputActions top;
    top.toggleFixedCamera = true;
    act(top);
    const auto floorRed = [&](float x, float z) {
        const auto camera = currentView(playerTransform());
        const float scale = height * 1.73f / (2.0f * camera.eye.y);
        std::array<unsigned char, 4> pixel{};
        glReadPixels(width / 2 + static_cast<int>((x - camera.eye.x) * scale),
                     height / 2 + static_cast<int>((camera.eye.z - z) * scale),
                     1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        return static_cast<int>(pixel[0]);
    };
    drawFrame(width, height);
    const int monitorOn = floorRed(3.35f, 3.25f);
    SceneLights activeLights{};
    addMonitorLights(activeLights);
    act(interact);
    const float offline = monitors_.front().remaining();
    SceneLights offlineLights{};
    addMonitorLights(offlineLights);
    if (offline < 5.9f || !activeLights[maxExposureLights].enabled ||
        offlineLights[maxExposureLights].enabled || !offlineLights[maxExposureLights + 1].enabled) {
        throw std::runtime_error("M14 test failed: switch did not disable only its own red projection");
    }
    drawFrame(width, height);
    const int monitorOff = floorRed(3.35f, 3.25f);
    if (monitorOn < monitorOff + 18) {
        throw std::runtime_error("M14 test failed: the switch did not darken the rendered red footprint");
    }
    act(top);
    walk(0, 0, 30);
    const float beforeRepeat = monitors_.front().remaining();
    act(interact);
    if (monitors_.front().remaining() >= beforeRepeat) {
        throw std::runtime_error("M14 test failed: repeated switch use extended the shutdown");
    }
    act(pause);
    const float paused = monitors_.front().remaining();
    walk(0, 0, 120);
    if (monitors_.front().remaining() != paused) {
        throw std::runtime_error("M14 test failed: paused shutdown timer advanced");
    }
    act(pause);
    walk(-1, 0, 67);
    walk(0, 0, 293);
    if (!monitors_.front().active() || !monitors_.back().active()) {
        throw std::runtime_error("M14 test failed: timer did not restore surveillance");
    }
    distractLookoutForTest();
    walk(1, 0, 67);
    act(interact);
    walk(0, 1, 104);
    if (!session_.playing() || std::abs(player_.position().z) > 0.02f) {
        throw std::runtime_error("M14 test failed: six seconds did not permit walking to the exhibition");
    }
    const auto toRail = [&] {
        walk(1, 0, 21);
        walk(0, 1, 70);
        act(interact);
        if (!session_.carrying()) {
            throw std::runtime_error("M14 test failed: could not collect the exhibit");
        }
        walk(-1, 0, 22);
        walk(0, 1, 103);
        if (!session_.playing() || std::abs(player_.position().z + 8.65f) > 0.03f ||
            grab_.target(world_, collision_, player_.position()) != static_cast<ObjectId>(54)) {
            throw std::runtime_error("M14 test failed: cover not reachable from the safe side");
        }
    };
    for (const bool sprint : {false, true}) {
        toRail();
        InputActions cutLights;
        cutLights.toggleLight = true;
        act(cutLights);
        // 60% of normal walking speed matches the crate's 1.8 m/s track speed.
        walk(sprint ? -1.0f : -0.6f, 0, sprint ? 83 : 230, sprint);
        if (!failedBy(201)) {
            throw std::runtime_error("M14 test failed: uncovered player bypassed the permanent monitor in darkness");
        }
        if (!sprint) {
            act(reset);
            toSwitch();
            act(interact);
            walk(0, 1, 104);
        }
    }

    act(reset);
    if (!monitors_.front().active() || !monitors_.back().active() || monitors_.front().alert() != 0.0f ||
        monitors_.back().alert() != 0.0f || world_.transform(static_cast<ObjectId>(54)).center.x != 3.3f) {
        throw std::runtime_error("M14 test failed: reload leaked monitor or cover state");
    }
    toSwitch();
    act(interact);
    walk(0, 1, 104);
    toRail();
    act(interact);
    if (grab_.held() != static_cast<ObjectId>(54)) {
        throw std::runtime_error("M14 test failed: dedicated cover could not be grabbed");
    }
    const float initialPitch = currentView(playerTransform()).forward.y;
    InputActions tilt;
    tilt.lookY = -80.0f;
    act(tilt);
    const float higher = currentView(playerTransform()).forward.y;
    tilt.lookY = 160.0f;
    act(tilt);
    const float lower = currentView(playerTransform()).forward.y;
    if (initialPitch < -0.90f || higher < initialPitch + 0.1f || lower > initialPitch - 0.1f) {
        throw std::runtime_error("M14 test failed: third-person pitch was locked while dragging the cover");
    }
    tilt.lookY = -80.0f;
    act(tilt);
    act(top);
    if (currentView(playerTransform()).forward.y != -1.0f) {
        throw std::runtime_error("M14 test failed: explicit overhead camera was unavailable in the extraction lane");
    }
    act(top);
    InputActions perspective;
    perspective.togglePerspective = true;
    act(perspective);
    if (!currentView(playerTransform()).hidePlayer) {
        throw std::runtime_error("M14 test failed: the first-person camera did not enter the extraction lane");
    }
    walk(-1, 0, 170);
    act(debug);
    const auto protectedOverlay = sceneOverlay(world_.snapshot(), playerTransform());
    if (!session_.playing() || monitors_.back().alert() != 0.0f ||
        protectedOverlay.blockedPoints.empty() || !protectedOverlay.exposedPoints.empty()) {
        throw std::runtime_error("M14 test failed: cover did not block scan points during traversal");
    }
    const Transform revealed{{0.0f, 0.70f, -8.65f}, {0.26f, 0.70f, 0.22f}};
    Monitor peek(monitors_.back().definition());
    peek.step(static_cast<float>(fixedStep), revealed, collision_);
    if (peek.alert() <= 0.0f) {
        throw std::runtime_error("M14 test failed: stepping beyond cover did not restart alert");
    }
    drawFrame(width, height);
    drawSessionPanel(width, height);
    drawDebugPanel(width, height);
    walk(-1, 0, 60);
    act(interact);
    walk(-1, 0, 22);
    if (session_.state() != SessionState::Escaped || monitors_.back().alert() != 0.0f) {
        throw std::runtime_error("M14 test failed: covered route did not permit extraction");
    }

    // Read the same patch of floor with a blocker in and out of the red light's path.
    const Monitor fixture({202, {0.0f, 3.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, 0.65f, 5.0f, true});
    auto fixtureScene = world_.snapshot();
    fixtureScene.lights = {};
    fixtureScene.lights[maxExposureLights] = fixture.projection();
    fixtureScene.boxes = {{ObjectId::Ground, {{0.0f, -0.15f, 0.0f}, {5.0f, 0.15f, 5.0f}}, 0.6f}};
    const CameraView fixtureView{{0.0f, 8.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                                 {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};
    const Transform fixturePlayer{{-20.0f, 0.7f, 0.0f}, {0.25f, 0.7f, 0.25f}};
    const auto sampleProjection = [&] {
        ++fixtureScene.frame;
        renderer_.pollLightProbes(fixtureScene);
        renderer_.drawLitScene(width, height, fixtureView, fixtureScene, fixturePlayer, false, {}, {}, {}, {});
        const int x = width / 2 + static_cast<int>(0.90f * height * 1.73f / 16.0f);
        std::array<unsigned char, 4> pixel{};
        glReadPixels(x, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        return static_cast<int>(pixel[0]);
    };
    const int uncoveredRed = sampleProjection();
    fixtureScene.boxes.push_back({ObjectId::Crate, {{0.45f, 1.5f, 0.0f}, {0.14f, 0.15f, 0.30f}}, 0.6f});
    const int coveredRed = sampleProjection();
    fixtureScene.boxes.back().transform.center.x = 1.8f;
    const int restoredRed = sampleProjection();
    fixtureScene.lights[maxExposureLights].enabled = false;
    const int unlitRed = sampleProjection();
    if (uncoveredRed < coveredRed + 18 || std::abs(uncoveredRed - restoredRed) > 2 ||
        std::abs(coveredRed - unlitRed) > 2) {
        throw std::runtime_error("M14 test failed: the box did not produce a moving shadow in the red projection");
    }
    Monitor fringe({203, {0.0f, 2.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 0.65f, 5.0f, true});
    fixtureScene.boxes.clear();
    const CollisionWorld emptyCollision(fixtureScene.boxes);
    Transform approaching{{0.0f, 2.0f, 4.70f}, {0.26f, 0.70f, 0.26f}};
    fringe.step(static_cast<float>(fixedStep), approaching, emptyCollision);
    approaching.center = {1.95f, 2.0f, 2.70f};
    fringe.step(static_cast<float>(fixedStep), approaching, emptyCollision);
    if (fringe.alert() != 0.0f) {
        throw std::runtime_error("M14 test failed: radial or angular fringe triggered an early alert");
    }
    approaching.center.x = 1.65f;
    fringe.step(static_cast<float>(fixedStep), approaching, emptyCollision);
    if (fringe.alert() <= 0.0f) {
        throw std::runtime_error("M14 test failed: the visible core did not build alert");
    }

    const CameraView airView{{-6.0f, 2.0f, 3.0f}, {0.0f, 0.0f, 1.0f},
                             {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    renderer_.setVolumetricLighting(true);
    const auto sampleAir = [&] {
        fixtureScene.lights[maxExposureLights] = fringe.projection();
        ++fixtureScene.frame;
        renderer_.pollLightProbes(fixtureScene);
        renderer_.drawLitScene(width, height, airView, fixtureScene, fixturePlayer, false, {}, {}, {}, {});
        std::array<unsigned char, 4> pixel{};
        glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        return static_cast<int>(pixel[0]);
    };
    const int litAir = sampleAir();
    fixtureScene.boxes.push_back({ObjectId::ThinWall, {{0.0f, 2.0f, 1.5f}, {4.0f, 3.0f, 0.10f}}, 0.6f});
    const int shadowedAir = sampleAir();
    fixtureScene.boxes.clear();
    fringe.suspend(6.0f);
    const int offlineAir = sampleAir();
    if (litAir < offlineAir + 12 || std::abs(shadowedAir - offlineAir) > 2) {
        throw std::runtime_error("M14 test failed: monitor beam was missing, leaked through a wall, or survived shutdown");
    }
    std::printf("Vestibule shutdown: %.2f s. Both monitors detected uncovered players; moving cover kept alert at 0%% and enabled extraction\n",
                offline);
    std::printf("Vestibule floor red channel: %d on, %d off. Dragged the cover in first person.\n",
                monitorOn, monitorOff);
    std::printf("Monitor floor red channel: %d exposed, %d covered, %d restored.\n",
                uncoveredRed, coveredRed, restoredRed);
    std::printf("Monitor beam red channel: %d lit, %d behind wall, %d offline. Fringe remained safe.\n",
                litAir, shadowedAir, offlineAir);
}

void Application::verifyMilestone15() {
    const auto frameLights = [&] {
        auto lights = world_.lights();
        addFlashlights(lights);
        return lights;
    };
    const auto before = frameLights();
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    for (int tick = 0; tick < 75; ++tick) advance(fixedStep, {});
    const auto after = frameLights();
    if (!before[1].directional || !before[1].enabled || !after[2].enabled || !after[3].enabled ||
        before[2].direction.x * after[2].direction.x >= 0.0f ||
        before[3].position.x == after[3].position.x) {
        throw std::runtime_error("M15 test failed: moon and guard-mounted flashlights are missing or static");
    }
    InputActions cutLamp;
    cutLamp.toggleLight = true;
    advance(fixedStep, cutLamp);
    const auto unlitLamp = frameLights();
    if (unlitLamp[0].enabled || !unlitLamp[1].enabled || !unlitLamp[2].enabled) {
        throw std::runtime_error("M15 test failed: L affected lights other than the exhibit spotlight");
    }
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    drawFrame(width, height);
    if (renderer_.shadowStats().updated != 5) {
        throw std::runtime_error("M15 test failed: normal rendering did not use the active light shadow maps");
    }
    glFinish();
    renderer_.pollLightProbes(world_.snapshot());

    const std::array<Transform, 2> players{{
        {{-2.0f, 0.55f, 0.0f}, {0.25f, 0.4f, 0.22f}},
        {{ 2.0f, 0.55f, 0.0f}, {0.25f, 0.4f, 0.22f}}
    }};
    SceneSnapshot scene = world_.snapshot();
    ++scene.generation;
    scene.boxes = {{ObjectId::Crate, {{-2.0f, 2.0f, 0.0f}, {0.85f, 0.22f, 0.85f}}, 1.0f}};
    auto spot = before[0];
    spot.position = {0.0f, 8.0f, 0.0f};
    spot.direction = {0.0f, -1.0f, 0.0f};
    spot.innerAngle = 0.40f;
    spot.outerAngle = 0.51f;
    spot.intensity = 5.0f;
    auto moon = before[1];
    moon.position = {0.0f, 2.0f, 0.0f};
    moon.direction = {0.0f, -1.0f, 0.0f};
    scene.lights = {spot, moon};
    const auto measure = [&] {
        if (!renderer_.captureLightProbes(scene, players.data(), static_cast<int>(players.size()))) {
            throw std::runtime_error("M15 test failed: no probe readback slot");
        }
        glFinish();
        ++scene.frame;
        const auto result = renderer_.pollLightProbes(scene);
        if (!result || result->count != static_cast<int>(players.size())) {
            throw std::runtime_error("M15 test failed: missing multi-light readback");
        }
        std::array<float, 2> totals{};
        for (std::size_t i = 0; i < players.size(); ++i) {
            totals[i] = result->exposures[i].total();
            const auto cpu = sampleCpuExposure(scene.lights, CollisionWorld(scene.boxes), players[i]);
            if (std::abs(totals[i] - cpu.total()) > 0.018f) {
                std::fprintf(stderr, "Probe %zu at crate x %.1f: CPU %.3f GPU %.3f (spot %d moon %d)\n",
                             i, scene.boxes.front().transform.center.x, cpu.total(), totals[i],
                             scene.lights[0].enabled, scene.lights[1].enabled);
                throw std::runtime_error("M15 test failed: CPU and GPU disagree away from shadow edges");
            }
        }
        return totals;
    };

    const auto both = measure();
    scene.lights[1].enabled = false;
    const auto spotOnly = measure();
    scene.lights[0].enabled = false;
    scene.lights[1].enabled = true;
    const auto moonOnly = measure();
    if (both[0] > 0.005f || spotOnly[1] < 0.09f || moonOnly[1] < 0.09f ||
        std::abs(both[1] - (spotOnly[1] + moonOnly[1])) > 0.005f) {
        throw std::runtime_error("M15 test failed: overlapping lights did not add their unoccluded contributions");
    }
    scene.lights[0].enabled = true;

    // The crate changes lanes, leaves both volumes, then returns along the same path.
    constexpr std::array<float, 12> route{-2, -2, 2, 2, 22, 24, 24, 2, 2, -2, -2, -2};
    std::array<std::array<float, 2>, route.size()> uncached{};
    std::array<double, 2> timings{};
    std::array<int, 2> redraws{};
    for (int pass = 0; pass < 2; ++pass) {
        ++scene.generation;
        renderer_.setShadowCaching(pass == 1);
        for (std::size_t i = 0; i < route.size(); ++i) {
            scene.boxes.front().transform.center.x = route[i];
            const auto exposure = measure();
            const auto stats = renderer_.shadowStats();
            const auto milliseconds = renderer_.shadowGpuMilliseconds();
            if (!milliseconds) throw std::runtime_error("M15 test failed: GPU shadow timer result missing");
            timings[pass] += *milliseconds;
            redraws[pass] += stats.updated;
            if (pass == 0) {
                uncached[i] = exposure;
            } else {
                const bool movedShadow = i == 0 || i == 2 || i == 4 || i == 7 || i == 9;
                if (stats.updated != (movedShadow ? 2 : 0) || stats.reused != (movedShadow ? 0 : 2) ||
                    std::abs(exposure[0] - uncached[i][0]) > 0.001f ||
                    std::abs(exposure[1] - uncached[i][1]) > 0.001f) {
                    throw std::runtime_error("M15 test failed: cached shadows changed the replay result");
                }
            }
        }
    }
    if (uncached[2][0] < 0.18f || uncached[2][1] > 0.005f ||
        uncached[4][0] < 0.18f || uncached[4][1] < 0.18f) {
        throw std::runtime_error("M15 test failed: old shadows remained when the crate moved away");
    }
    std::printf("Mixed exposure %.3f = spotlight %.3f + moon %.3f; both old shadows cleared\n",
                both[1], spotOnly[1], moonOnly[1]);
    std::printf("Shadow replay (%zu frames): cache off %d redraws / %.3f ms, on %d redraws / %.3f ms GPU\n",
                route.size(), redraws[0], timings[0], redraws[1], timings[1]);
}

void Application::verifyMilestone16() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    InputActions top;
    top.toggleFixedCamera = true;
    advance(fixedStep, top);
    const auto brightness = [&] {
        int sum = 0;
        for (int x = width / 2 - width / 8; x < width / 2 + width / 8; x += 16) {
            for (int y = height / 2 - height / 8; y < height / 2 + height / 8; y += 16) {
                sum += readGreen(x, y);
            }
        }
        return sum;
    };
    drawFrame(width, height);
    const int exhibitionWithBeam = brightness();
    glFinish();
    InputActions toggle;
    toggle.toggleVolumetricLighting = true;
    advance(fixedStep, toggle);
    drawFrame(width, height);
    const int exhibitionWithoutBeam = brightness();
    const auto withBeam = playerExposure_.comparison();
    glFinish();
    drawFrame(width, height);
    const auto withoutBeam = playerExposure_.comparison();
    if (exhibitionWithBeam <= exhibitionWithoutBeam + 100 || !withBeam || !withoutBeam ||
        withBeam->gpu.exposures[0].points != withoutBeam->gpu.exposures[0].points) {
        throw std::runtime_error("M16 test failed: beam toggle must change the exhibition image without changing light probes");
    }

    auto scene = world_.snapshot();
    ++scene.generation;
    scene.boxes.clear();
    auto lamp = scene.lights[0];
    lamp.position = {0.0f, 2.0f, 0.0f};
    lamp.direction = {0.0f, 0.0f, 1.0f};
    lamp.innerAngle = 0.30f;
    lamp.outerAngle = 0.50f;
    scene.lights = {lamp};
    const CameraView side{{-6.0f, 2.0f, 4.0f}, {0.0f, 0.0f, 1.0f},
                          {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    const Transform player{{-20.0f, 0.7f, 0.0f}, {0.25f, 0.7f, 0.25f}};
    const auto beamAtCenter = [&] {
        const auto sample = [&](bool enabled) {
            renderer_.setVolumetricLighting(enabled);
            ++scene.frame;
            renderer_.pollLightProbes(scene);
            renderer_.drawLitScene(width, height, side, scene, player, false, {}, {}, {}, {});
            glFinish();
            return readGreen(width / 2, height / 2);
        };
        const int baseline = sample(false);
        return sample(true) - baseline;
    };
    const int clear = beamAtCenter();

    scene.boxes.push_back({ObjectId::Crate, {{0.0f, 2.0f, 2.0f}, {0.90f, 0.50f, 0.30f}}, 0.75f});
    const int crateShadow = beamAtCenter();
    scene.boxes.back().transform.center.x = 4.0f;
    const int crateMoved = beamAtCenter();

    // A wall spanning the cone blocks the lamp even when viewed from farther down the beam.
    scene.boxes = {{ObjectId::ThinWall, {{0.0f, 2.0f, 2.0f}, {4.0f, 3.0f, 0.10f}}, 0.60f}};
    const int wallShadow = beamAtCenter();
    // This wall faces the camera alone. Its mask isolates the camera depth check from the shadow map.
    scene.boxes = {{ObjectId::ThinWall, {{-3.5f, 2.0f, 4.0f}, {0.10f, 3.0f, 3.0f}}, 0.60f,
                    CollisionMask::None}};
    const int cameraDepth = beamAtCenter();
    scene.boxes.clear();
    scene.lights[0].position.z = 6.0f;
    const int lampMoved = beamAtCenter();
    scene.lights[0] = lamp;
    scene.lights[0].enabled = false;
    const int lampOff = beamAtCenter();

    scene.lights[0] = lamp;
    width /= 2;
    height /= 2;
    const int resized = beamAtCenter();
    std::printf("Beam green delta: clear %d, box %d, box moved %d, wall shadow %d, camera depth %d, "
                "lamp moved %d, lamp off %d, resized %d\n",
                clear, crateShadow, crateMoved, wallShadow, cameraDepth, lampMoved, lampOff, resized);
    if (clear < 15 || crateShadow > clear - 10 || std::abs(crateMoved - clear) > 2 ||
        wallShadow > 1 || cameraDepth > 1 || lampMoved > 1 || lampOff != 0 || std::abs(resized - clear) > 2) {
        throw std::runtime_error("M16 test failed: unexpected beam brightness after occlusion, movement or resize");
    }
}

void Application::verifyMilestone17() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    InputActions top;
    top.toggleFixedCamera = true;
    top.holdPatrol = true;
    advance(fixedStep, top);
    drawFrame(width, height);
    glFinish();
    drawFrame(width, height);
    const auto baseline = playerExposure_.comparison();
    if (!baseline) throw std::runtime_error("M17 test failed: missing initial gameplay probes");
    for (const auto effect : {&InputActions::toggleAmbientOcclusion, &InputActions::toggleBloom,
                              &InputActions::toggleToneMapping}) {
        InputActions input;
        input.*effect = true;
        advance(fixedStep, input);
        drawFrame(width, height);
        glFinish();
        drawFrame(width, height);
        const auto comparison = playerExposure_.comparison();
        if (!comparison || baseline->gpu.exposures[0].points != comparison->gpu.exposures[0].points ||
            baseline->cpu.points != comparison->cpu.points) {
            throw std::runtime_error("M17 test failed: a visual toggle changed gameplay light probes");
        }
    }

    auto scene = world_.snapshot();
    ++scene.generation;
    const auto moon = scene.lights[1];
    auto lamp = scene.lights[0];
    const Transform player{{-20.0f, 0.7f, 0.0f}, {0.25f, 0.7f, 0.25f}};
    const CameraView topView{{0.0f, 5.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                             {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};
    const CameraView frontView{{0.0f, 1.0f, 4.0f}, {1.0f, 0.0f, 0.0f},
                               {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}};
    const auto render = [&](const CameraView& view, PostEffects effects) {
        renderer_.setPostEffects(effects);
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width, height, view, scene, player, false, {}, {}, {}, {});
        glFinish();
    };
    const auto greenAtFloor = [&](float x, float z) {
        const float scale = height * 1.73f / 10.0f;
        return readGreen(width / 2 + static_cast<int>(x * scale), height / 2 - static_cast<int>(z * scale));
    };
    scene.boxes = {{ObjectId::Ground, {{0.0f, -0.15f, 0.0f}, {5.0f, 0.15f, 5.0f}}, 0.60f},
                   {ObjectId::DisplayBase, {{0.0f, 0.31f, 0.0f}, {0.7f, 0.31f, 0.7f}}, 0.60f}};
    scene.lights = {};
    render(topView, {false, false, true});
    const int contactWithout = greenAtFloor(0.86f, 0.04f);
    const int openWithout = greenAtFloor(2.5f, 0.0f);
    render(topView, {true, false, true});
    const int contactWith = greenAtFloor(0.86f, 0.04f);
    const int openWith = greenAtFloor(2.5f, 0.0f);
    if (contactWithout - contactWith < 4 || std::abs(openWithout - openWith) > 1) {
        std::fprintf(stderr, "Contact %d/%d, open %d/%d\n", contactWithout, contactWith, openWithout, openWith);
        throw std::runtime_error("M17 test failed: SSAO must darken the contact without dimming open floor");
    }

    scene.lights[1] = moon;
    render(topView, {false, false, true});
    const int moonOpen = greenAtFloor(2.5f, 0.0f);
    const int moonShadow = greenAtFloor(-0.49f * moon.direction.x / moon.direction.y,
                                         -0.49f * moon.direction.z / moon.direction.y);
    if (moonOpen - moonShadow < 10) {
        throw std::runtime_error("M17 test failed: moonlit floor and pillar shadow lack contrast");
    }

    lamp.position = {0.0f, 1.0f, -2.0f};
    scene.lights = {lamp};
    scene.boxes = {{ObjectId::LampHead, {{0.0f, 1.0f, -2.0f}, {0.32f, 0.18f, 0.20f}}, 0.75f}};
    const auto lampSamples = [&] {
        return std::array<int, 2>{readGreen(width / 2, height / 2), readGreen(width / 2 + 30, height / 2)};
    };
    renderer_.setVolumetricLighting(false);
    render(frontView, {false, false, true});
    const auto mapped = lampSamples();
    render(frontView, {false, true, true});
    const auto bloom = lampSamples();
    render(frontView, {false, false, false});
    const auto clipped = lampSamples();
    if (bloom[1] - mapped[1] < 4 || mapped[0] >= clipped[0] || clipped[0] < 250) {
        std::fprintf(stderr, "Lamp center %d/%d, halo %d/%d\n", mapped[0], clipped[0], mapped[1], bloom[1]);
        throw std::runtime_error("M17 test failed: bloom halo or highlight roll-off missing");
    }

    width = width / 2 + 1;
    height = height / 2 + 1;
    render(frontView, {});
    if (readGreen(width / 2, height / 2) < 220) {
        throw std::runtime_error("M17 test failed: HDR targets did not follow the render size");
    }

    lamp.position = {0.0f, 2.0f, 0.0f};
    lamp.direction = {0.0f, 0.0f, 1.0f};
    lamp.innerAngle = 0.30f;
    lamp.outerAngle = 0.50f;
    scene.lights = {lamp};
    scene.boxes.clear();
    const CameraView sideView{{-6.0f, 2.0f, 4.0f}, {0.0f, 0.0f, 1.0f},
                              {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}};
    const auto beamDifference = [&] {
        renderer_.setVolumetricLighting(false);
        render(sideView, {true, false, true});
        const int baseline = readGreen(width / 2, height / 2);
        renderer_.setVolumetricLighting(true);
        render(sideView, {true, false, true});
        return readGreen(width / 2, height / 2) - baseline;
    };
    const int clearBeam = beamDifference();
    scene.boxes = {{ObjectId::ThinWall, {{-3.5f, 2.0f, 4.0f}, {0.10f, 3.0f, 3.0f}}, 0.60f,
                    CollisionMask::None}};
    if (clearBeam < 12 || std::abs(beamDifference()) > 1) {
        throw std::runtime_error("M17 test failed: the HDR beam ignored the opaque scene depth");
    }
    std::printf("SSAO contact %d -> %d (open %d -> %d); moon open/shadow %d/%d; bloom halo %d -> %d; "
                "lamp highlight clamp/tone map %d/%d. Gameplay probes identical.\n",
                contactWithout, contactWith, openWithout, openWith, moonOpen, moonShadow,
                mapped[1], bloom[1], clipped[0], mapped[0]);
}

void Application::distractLookoutForTest() {
    InputActions toss;
    toss.throwDecoy = true;
    toss.lookX = 245.0f;
    advance(fixedStep, toss);
    InputActions faceForward;
    faceForward.lookX = -toss.lookX;
    advance(fixedStep, faceForward);
    for (int i = 0; i < 90; ++i) {
        advance(fixedStep, {});
        if (std::any_of(guards_.begin(), guards_.end(), [](const GuardAI& guard) {
            return guard.id() == 103 && guard.investigatingDecoy();
        })) return;
    }
    throw std::runtime_error("Lookout did not investigate the thrown decoy");
}

// From the reception threshold, take the staff entrance to the release and retrace the route.
void Application::visitCaseSwitchForTest() {
    const auto walk = [&](float x, float forward, int ticks) {
        InputActions input;
        input.strafe = x;
        input.forward = forward;
        for (int i = 0; i < ticks; ++i) advance(fixedStep, input);
    };
    walk(1, 0, 263);
    walk(0, 1, 103);
    walk(-1, 0, 50);
    walk(0, 1, 122);
    walk(1, 0, 19);
    walk(0, 1, 76);
    InputActions perspective;
    perspective.togglePerspective = true;
    advance(fixedStep, perspective);
    if (!currentView(playerTransform()).hidePlayer) throw std::runtime_error("Workshop first-person view unavailable");
    advance(fixedStep, perspective);
    InputActions use;
    use.interact = true;
    advance(fixedStep, use);
    if (!caseOpen_ || caseLiftProgress_ >= 1.0f) {
        const Vec3 feet = player_.position();
        std::fprintf(stderr, "Release failed at %.2f %.2f, state %d\n",feet.x,feet.z,int(session_.state()));
        throw std::runtime_error("Workshop release failed to lift display cover");
    }
    walk(0, -1, 76);
    if (world_.transform(ObjectId::DisplayGlass).center.y < 3.0f) {
        throw std::runtime_error("Display cover did not complete its lift");
    }
    walk(-1, 0, 19);
    walk(0, -1, 122);
    walk(1, 0, 50);
    walk(0, -1, 103);
    walk(-1, 0, 263);
}

void Application::verifyMilestone24() {
    const auto lamp = world_.light().position;
    const Vec3 feet{lamp.x + 0.80f, 0.0f, lamp.z + 3.15f};
    player_.spawn(feet, 0.0f);
    camera_.face(std::atan2(lamp.x - feet.x, feet.z - lamp.z));
    InputActions aim;
    aim.togglePerspective = true;
    const auto body = playerTransform();
    const float eyeY = body.center.y + body.halfSize.y - 0.10f;
    const float pitch = -std::atan2(lamp.y - eyeY, std::hypot(lamp.x - feet.x, lamp.z - feet.z));
    aim.lookY = (pitch - 0.22f) / 0.003f;
    advance(fixedStep, aim);
    if (!aimedLamp()) throw std::runtime_error("M24 aim did not acquire the main lamp");

    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto capture = [&](const char* filename) {
        drawFrame(width, height);
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width)*height*4);
        glReadPixels(0,0,width,height,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        saveFrame(filename, width, height, pixels);
        return pixels;
    };

    InputActions toggle;
    toggle.toggleLight = true;
    advance(fixedStep, toggle);
    if (world_.light().enabled || world_.lampBroken()) throw std::runtime_error("M24 L damaged the intact lamp");
    advance(fixedStep, toggle);
    if (!world_.light().enabled) throw std::runtime_error("M24 intact lamp did not relight");
    const auto before = capture("m24-lamp-before.bmp");

    InputActions toss;
    toss.throwDecoy = true;
    advance(fixedStep, toss);
    if (world_.lampBroken()) throw std::runtime_error("M24 lamp broke before impact");
    for (int i = 0; i < 90 && !world_.lampBroken(); ++i) advance(fixedStep, {});
    if (world_.light().enabled || !world_.lampBroken())
        throw std::runtime_error("M24 bell did not break the lamp on contact");
    const auto count = [&](ParticleKind kind) {
        return std::count_if(particles_.active().begin(), particles_.active().end(),
                             [kind](const EventParticle& p) { return p.kind == kind; });
    };
    if (count(ParticleKind::Glass) != 15 || count(ParticleKind::Spark) != 15 ||
        count(ParticleKind::Ring) != 1) throw std::runtime_error("M24 impact did not emit the expected particles");

    advance(fixedStep, toggle);
    if (world_.light().enabled) throw std::runtime_error("M24 L relit the broken lamp");
    for (int i = 0; i < 6; ++i) advance(fixedStep, {});
    const auto burst = capture("m24-shatter.bmp");
    for (int i = 0; i < 155; ++i) advance(fixedStep, {});
    if (!particles_.active().empty()) throw std::runtime_error("M24 particles were not reclaimed");
    const auto after = capture("m24-lamp-broken.bmp");
    int burstPixels = 0;
    int darkenedPixels = 0;
    for (std::size_t i = 0; i < before.size(); i += 4) {
        if (burst[i+1] > after[i+1] + 20) ++burstPixels;
        if (before[i+1] > after[i+1] + 20) ++darkenedPixels;
    }
    std::printf("Lamp impact: %d bright burst pixels, %d darkened pixels.\n", burstPixels, darkenedPixels);
    if (burstPixels < 30 || darkenedPixels < 100)
        throw std::runtime_error("M24 rendered burst or lamp shutoff was not visible");

    particles_.impact(feet);
    InputActions restart;
    restart.resetScene = true;
    advance(fixedStep, restart);
    if (!world_.light().enabled || world_.lampBroken() || !particles_.active().empty() || noises_.decoyPosition())
        throw std::runtime_error("M24 restart did not restore the lamp and clear effects");

    // A solid obstacle wins over the aimed lamp even on the assisted path.
    NoiseActions blocked;
    SceneBoxes boxes = world_.boxes();
    boxes.push_back({ObjectId::Crate, {{feet.x,1.7f,feet.z-0.52f},{0.65f,1.7f,0.10f}},1.0f});
    const CollisionWorld collision(boxes);
    blocked.throwDecoy(feet, {0,0,-1}, lamp);
    std::optional<DecoyImpact> hit;
    for (int i = 0; i < 90 && !hit; ++i) hit = blocked.stepDecoy(fixedStep, collision);
    if (!hit || hit->object != ObjectId::Crate || world_.breakLight(hit->object))
        throw std::runtime_error("M24 aimed bell passed through cover");
}

void Application::verifyMilestone23() {
    auto scene = world_.snapshot();
    addMonitorLights(scene.lights);
    addFlashlights(scene.lights);
    const Vec3 belowSkylight{-2.35f, 3.8f, -4.65f};
    const Vec3 aboveSkylight{-2.35f, 4.9f, -4.65f};
    if (!collision_.castSegment(belowSkylight, aboveSkylight, CollisionMask::Camera) ||
        collision_.castSegment(belowSkylight, aboveSkylight, CollisionMask::Light)) {
        throw std::runtime_error("Gallery skylight must stop the camera and transmit light");
    }
    const Vec3 moonDirection = scene.lights[1].direction;
    const auto moonBlocked = [&](Vec3 point) {
        const Vec3 sky{point.x - 15.0f * moonDirection.x, point.y - 15.0f * moonDirection.y,
                       point.z - 15.0f * moonDirection.z};
        return collision_.castSegment(point, sky, CollisionMask::Light).has_value();
    };
    if (moonBlocked({5.3f, 0.06f, -5.65f}) || !moonBlocked({4.4f, 1.4f, -1.5f}) ||
        !collision_.castSegment({10.5f, 2.7f, -3.4f}, {10.5f, 4.1f, -3.4f}, CollisionMask::Light)) {
        throw std::runtime_error("Museum roof failed to separate the moonlit opening from the ceilings");
    }
    if (collision_.castSegment({3.3f, 1.2f, -7.2f}, {3.3f, 1.2f, -8.4f}, CollisionMask::Solid, 0.25f) ||
        !collision_.castSegment({3.3f, 2.7f, -7.2f}, {3.3f, 2.7f, -8.4f}, CollisionMask::Solid)) {
        throw std::runtime_error("Loading doorway lost its clear passage or header");
    }
    ThirdPersonCamera loadingCamera;
    loadingCamera.face(1.5708f);
    const Vec3 loadingTarget{6.2f, 0.95f, -8.65f};
    const auto shallow = loadingCamera.view(loadingTarget, collision_);
    loadingCamera.orbit(0.0f, 310.0f);
    const auto steep = loadingCamera.view(loadingTarget, collision_);
    if (shallow.eye.y >= 2.95f || steep.eye.y >= 2.95f ||
        steep.forward.y >= shallow.forward.y - 0.4f ||
        std::hypot(steep.eye.x - loadingTarget.x, steep.eye.y - loadingTarget.y) < 1.0f) {
        throw std::runtime_error("Loading ceiling clipped or locked the third-person camera");
    }
    if (collision_.castSegment({0.0f,1.2f,7.6f}, {0.0f,1.2f,5.3f}, CollisionMask::Solid, 0.25f) ||
        !collision_.castSegment({0.0f,2.55f,7.6f}, {0.0f,2.55f,5.3f}, CollisionMask::Light)) {
        throw std::runtime_error("Entrance reveal blocked the walkway or leaked light through its lintel");
    }
    const Vec3 releaseEye{11.6f,1.30f,-9.65f};
    const Vec3 closedCover{4.4f,1.25f,-4.8f};
    const Vec3 raisedCover{4.4f,3.45f,-4.8f};
    const auto inspectionPane = collision_.castSegment(releaseEye, closedCover, CollisionMask::Solid);
    if (!inspectionPane || inspectionPane->object != static_cast<ObjectId>(899) ||
        collision_.castSegment(releaseEye, closedCover, CollisionMask::Sight) ||
        collision_.castSegment(releaseEye, raisedCover, CollisionMask::Sight)) {
        throw std::runtime_error("Case release sightline is obscured or its window is passable");
    }
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const Transform hidden{{-30,1,0},{0.25f,0.7f,0.22f}};
    const auto frame = [&](Vec3 eye, float yaw, float pitch, const char* filename,
                           std::optional<DecoyPose> decoy = {}) {
        const float c = std::cos(yaw), s = std::sin(yaw), h = std::cos(pitch), v = std::sin(pitch);
        const CameraView view{eye,{c,0,s},{-s*v,h,c*v},{s*h,v,-c*h}};
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width,height,view,scene,hidden,false,guards_,decoy,
                               world_.transform(world_.definition().objective),{},sceneOverlay(scene,hidden));
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width)*height*4);
        glReadPixels(0,0,width,height,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
        if (filename) saveFrame(filename,width,height,pixels);
        return pixels;
    };
    NoiseActions toss;
    toss.throwDecoy({0,0,13.6f},{0,0,-1});
    for (int i=0; i<90 && !toss.stepDecoy(fixedStep,collision_); ++i) {}
    if (const auto bell = toss.decoyPose()) {
        const auto center = bell->center;
        frame({center.x-0.88f,center.y+0.56f,center.z-0.32f},1.92f,-0.54f,
              "brass-bell.bmp",bell);
    }
    frame({2.52f,1.56f,2.6f},0.53f,0.14f,"monitor-mount.bmp");
    frame({-4.85f,1.24f,-2.78f},-2.95f,-0.06f,"guard-flashlight.bmp");
    frame({3.9f,1.50f,-1.3f},0.05f,-0.09f,"m23-gallery.bmp");
    frame({10.0f,1.55f,0.75f},0.56f,-0.07f,"m23-workshop.bmp");
    frame({6.65f,1.55f,-8.50f},-1.15f,-0.095f,"m23-loading.bmp");
    frame({-1.5f,1.55f,0.5f},0.05f,0.56f,"gallery-skylight.bmp");
    frame({10.0f,1.55f,0.75f},0.64f,0.28f,"workshop-ceiling.bmp");
    frame({5.8f,1.55f,-9.3f},-1.57f,0.12f,"loading-ceiling.bmp");
    frame({-0.42f,1.40f,9.15f},0.19f,-0.09f,"reception-approach.bmp");
    frame({0.52f,1.35f,4.65f},-2.89f,-0.12f,"reception-return.bmp");
    frame({3.62f,1.44f,5.85f},-0.02f,-0.085f,"security-station.bmp");
    frame({2.20f,1.47f,-8.66f},-1.09f,-0.52f,"freight-lane.bmp");
    const auto cover = std::find_if(scene.boxes.begin(), scene.boxes.end(),
        [](const SceneBox& box) { return box.id == ObjectId::DisplayGlass; });
    if (cover == scene.boxes.end()) throw std::runtime_error("Missing exhibit cover");
    const auto closed = frame(releaseEye,-2.16f,0.12f,"case-inspection-closed.bmp");
    cover->transform.center.y = raisedCover.y;
    const auto opened = frame(releaseEye,-2.16f,0.12f,"case-inspection-open.bmp");
    cover->transform.center.y = closedCover.y;
    int coverPixels = 0;
    for (int y = height / 3; y < height * 2 / 3; ++y) {
        for (int x = width / 3; x < width * 2 / 3; ++x) {
            const int i = (y * width + x) * 4;
            if (std::abs(closed[i + 2] - opened[i + 2]) > 12) ++coverPixels;
        }
    }
    if (coverPixels < 100) throw std::runtime_error("Display cover movement is not visible from the release");
    const Vec3 overlook{9.75f,1.52f,-9.27f};
    const auto before = frame(overlook,-1.50f,-0.08f,"m23-overlook.bmp");
    const auto crate = std::find_if(scene.boxes.begin(),scene.boxes.end(),
        [](const SceneBox& box) { return box.id == static_cast<ObjectId>(54); });
    if (crate == scene.boxes.end()) throw std::runtime_error("Missing extraction cover");
    crate->transform.center.x = -3.6f;
    const auto after = frame(overlook,-1.50f,-0.08f,nullptr);
    int changed = 0;
    for (int y=height/3; y<2*height/3; ++y) for (int x=width/3; x<2*width/3; ++x) {
        const int i=(y*width+x)*4;
        if (std::abs(after[i+2]-before[i+2]) > 12) ++changed;
    }
    std::printf("Workshop overlook: %d changed cover pixels.\n",changed);
    if (changed < 150) throw std::runtime_error("Extraction crate not visible through workshop window");
}

void Application::verifyMilestone22() {
    auto scene = world_.snapshot();
    const auto base = world_.transform(world_.definition().objective);
    const auto p = base.center;
    const CameraView view{{p.x, p.y + base.halfSize.y + 0.37f, p.z + 1.85f},
                          {1,0,0}, {0,1,0}, {0,0,-1}};
    const Transform hidden{{-25,1,0},{0.25f,0.7f,0.22f}};
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const auto capture = [&](bool masks, bool reflections, bool showExhibit, const char* filename) {
        renderer_.setGalleryComparison(masks, reflections);
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width, height, view, scene, hidden, false, {}, {},
                               showExhibit ? std::optional<Transform>{base} : std::nullopt, {});
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
        glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());
        if (filename) {
            saveFrame(filename, width, height, pixels);
        }
        return pixels;
    };
    const auto full = capture(true, true, true, "m22-gallery.bmp");
    const auto uniform = capture(false, true, true, "m22-no-mask.bmp");
    const auto unreflected = capture(true, false, true, "m22-no-reflection.bmp");
    const auto empty = capture(true, true, false, nullptr);
    const auto changed = [&](const auto& other, int threshold) {
        int count = 0;
        for (int y = height / 2 - height / 6; y < height / 2 + height / 6; ++y) {
            for (int x = width / 2 - height / 5; x < width / 2 + height / 5; ++x) {
                const int offset = (y * width + x) * 4;
                int delta = 0;
                for (int c = 0; c < 3; ++c) delta += std::abs(full[offset+c] - other[offset+c]);
                if (delta > threshold) ++count;
            }
        }
        return count;
    };
    const int masks = changed(uniform, 4);
    const int reflection = changed(unreflected, 8);
    const int visible = changed(empty, 36);
    std::printf("Gallery changed pixels: roughness %d, reflection %d, exhibit through glass %d.\n",
                masks, reflection, visible);
    if (masks < 50 || reflection < 200 || visible < 200)
        throw std::runtime_error("M22 gallery surface or glass comparison failed");
}

void Application::verifyMilestone20() {
    auto scene = world_.snapshot();
    // Isolate the real museum moon, casters and wall lamp from the moving patrols.
    scene.lights[0].enabled = false;
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    const CameraView top{{-2.4f, 6.0f, 4.0f}, {1,0,0}, {0,0,-1}, {0,-1,0}};
    const Transform hidden{{-25,1,0},{0.25f,0.7f,0.22f}};
    const auto render = [&](const CameraView& view) {
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width, height, view, scene, hidden, false, {}, {},
                               world_.transform(world_.definition().objective), {});
        glFinish();
    };
    const auto sample = [&](float x, float y, float z) {
        const float scale = height * 1.73f / (2.0f * (top.eye.y - y));
        std::array<unsigned char,4> pixel{};
        glReadPixels(width/2 + int((x-top.eye.x)*scale), height/2 - int((z-top.eye.z)*scale),
                     1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel.data());
        return pixel;
    };
    renderer_.setWallLamp(false);
    render(top);
    const int moonlit = sample(-1.45f,0,3.51f)[2];
    const int mullion = sample(-1.45f,0,4.04f)[2];
    const int stone = sample(-2.1f,1.1f,2.6f)[0];
    renderer_.setWallLamp(true);
    render(top);
    const int warmStone = sample(-2.1f,1.1f,2.6f)[0];
    std::printf("Reception floor blue: pane %d, mullion %d. Desk red: %d -> %d.\n",
                moonlit, mullion, stone, warmStone);
    if (moonlit < mullion + 8 || warmStone < stone + 12)
        throw std::runtime_error("M20 reception lighting contrast failed");
    const std::array<Transform,2> players{{
        {{-2.85f,0.70f,3.78f},{0.25f,0.70f,0.22f}},
        {{-2.85f,0.70f,6.10f},{0.25f,0.70f,0.22f}}
    }};
    const auto probes = [&] {
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        if (!renderer_.captureLightProbes(scene,players.data(),2)) throw std::runtime_error("M20 missing probe slot");
        glFinish();
        ++scene.frame;
        const auto result = renderer_.pollLightProbes(scene);
        if (!result || result->count != 2) throw std::runtime_error("M20 missing reception probes");
        return result->exposures;
    };
    const auto warm = probes();
    renderer_.setWallLamp(false);
    const auto cool = probes();
    std::array<float,2> alerts{};
    for (std::size_t i=0; i<players.size(); ++i) {
        const auto cpu = sampleCpuExposure(scene.lights,collision_,players[i]);
        const auto gpu = cool[i];
        std::printf("Position %zu CPU %.2f %.2f %.2f, GPU %.2f %.2f %.2f\n",i,
            cpu.points[0],cpu.points[1],cpu.points[2],gpu.points[0],gpu.points[1],gpu.points[2]);
        for (std::size_t j=0; j<3; ++j) {
            if (std::abs(cpu.points[j]-gpu.points[j]) > 0.02f || warm[i].points[j] != gpu.points[j])
                throw std::runtime_error("M20 window visibility probes disagree");
        }
        const Vec3 p = players[i].center;
        GuardAI guard({999, {{p.x+2.55f,0,p.z},{p.x,0,p.z}}, {}});
        guard.step(0.5f,players[i],gpu.total(),collision_,true);
        alerts[i] = guard.alert();
    }
    if (cool[0].total() < cool[1].total()+0.05f || alerts[0] <= alerts[1])
        throw std::runtime_error("M20 reception shadow did not reduce guard detection");
}

void Application::verifyMilestone19() {
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    InputActions interact;
    interact.interact = true;
    const auto walk = [&](float x, float forward, int ticks) {
        InputActions input;
        input.strafe = x;
        input.forward = forward;
        for (int i = 0; i < ticks; ++i) advance(fixedStep, input);
    };
    const auto checkpoint = [&](float x, float z, const char* name) {
        const Vec3 feet = player_.position();
        if (!session_.playing() || std::hypot(feet.x - x, feet.z - z) > 0.07f) {
            std::fprintf(stderr, "%s: player at %.2f, %.2f, state %d\n", name, feet.x, feet.z,
                         static_cast<int>(session_.state()));
            throw std::runtime_error("M19 workshop traversal failed");
        }
    };
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    walk(0, 1, 136);
    drawFrame(width, height);
    checkpoint(0, 5.2f, "reception");
    const Vec3 eye{0, 1.22f, 5.2f};
    const Vec3 vase{4.4f, 1.1f, -4.8f};
    if (collision_.castSegment(eye, vase, CollisionMask::Sight, 0, ObjectId::DisplayBase) ||
        !collision_.castSegment({11,1.35f,-9.5f},{5,1.35f,-9.5f}, CollisionMask::Solid) ||
        collision_.castSegment({11,1.35f,-9.5f},{5,1.35f,-9.5f}, CollisionMask::Sight)) {
        throw std::runtime_error("M19 exhibit sightline or loading overlook window failed");
    }
    if (!collision_.castSegment({9,1.25f,-6},{6,1.25f,-6},CollisionMask::Solid)) {
        throw std::runtime_error("Workshop side door must be sealed");
    }
    walk(1, 0, 67);
    advance(fixedStep, interact);
    if (monitors_.front().active()) throw std::runtime_error("Monitor switch required a decoy");
    walk(0, 1, 104);
    walk(1, 0, 21);
    walk(0, 1, 70);
    checkpoint(4.4f, -3.5f, "locked exhibit");
    advance(fixedStep, interact);
    if (session_.carrying()) throw std::runtime_error("Closed display allowed collection");
    InputActions reset;
    reset.resetScene = true;
    advance(fixedStep, reset);
    walk(0, 1, 136);
    visitCaseSwitchForTest();
    checkpoint(0,5.2f,"reception return");
    distractLookoutForTest();
    walk(1,0,67);
    advance(fixedStep, interact);
    walk(0,1,104);
    walk(1,0,21);
    walk(0,1,70);
    advance(fixedStep, interact);
    if (!session_.carrying()) throw std::runtime_error("Released exhibit could not be collected");
    walk(-1, 0, 22);
    walk(0, 1, 103);
    advance(fixedStep, interact);
    if (grab_.held() != static_cast<ObjectId>(54)) throw std::runtime_error("M19 cover unavailable");
    walk(-1, 0, 230);
    advance(fixedStep, interact);
    walk(-1, 0, 22);
    if (session_.state() != SessionState::Escaped) throw std::runtime_error("M19 extraction failed");
    advance(fixedStep,start);
    if (caseOpen_ || world_.transform(ObjectId::DisplayGlass).center.y > 2.0f) throw std::runtime_error("Display failed to relock");
}

void Application::verifyMilestone18() {
    int width, height;
    glfwGetFramebufferSize(window_.handle(), &width, &height);
    InputActions start;
    start.confirm = true;
    advance(fixedStep, start);
    InputActions hold;
    hold.holdPatrol = true;
    advance(fixedStep, hold);
    drawFrame(width, height);
    glFinish();
    drawFrame(width, height);
    const auto baseline = playerExposure_.comparison();
    InputActions compare;
    compare.toggleNormalMaps = true;
    compare.toggleRoughnessOverride = true;
    advance(fixedStep, compare);
    drawFrame(width, height);
    glFinish();
    drawFrame(width, height);
    const auto compared = playerExposure_.comparison();
    if (!baseline || !compared || baseline->cpu.points != compared->cpu.points ||
        baseline->gpu.exposures[0].points != compared->gpu.exposures[0].points) {
        throw std::runtime_error("M18 test failed: material comparison changed gameplay exposure");
    }
    advance(fixedStep, compare);

    SceneSnapshot scene = world_.snapshot();
    ++scene.generation;
    SceneLight lamp;
    lamp.position = {0.0f, 3.5f, 0.0f};
    lamp.direction = {0.0f, -1.0f, 0.0f};
    lamp.innerAngle = 0.47f;
    lamp.outerAngle = 0.71f;
    lamp.range = 12.0f;
    lamp.intensity = 4.0f;
    lamp.enabled = true;
    scene.lights = {lamp};
    scene.boxes = {
        {ObjectId::Ground, {{-0.90f,-0.15f,0}, {0.89f,0.15f,1.8f}}, 1.0f, CollisionMask::Opaque,
         1.0f, MeshKind::Box, MaterialKind::Marble},
        {ObjectId::ThinWall, {{0.90f,-0.15f,0}, {0.89f,0.15f,1.8f}}, 1.0f, CollisionMask::Opaque,
         1.0f, MeshKind::Box, MaterialKind::Brass},
        {ObjectId::DisplayBase, {{-1.25f,0.30f,-0.85f}, {0.24f,0.30f,0.24f}}, 1.0f, CollisionMask::None,
         1.0f, MeshKind::Column, MaterialKind::Limestone},
        {ObjectId::Crate, {{-1.25f,0.30f,0.85f}, {0.24f,0.30f,0.24f}}, 1.0f, CollisionMask::None,
         1.0f, MeshKind::Column, MaterialKind::Limestone},
    };
    const CameraView view{{0.0f, 4.6f, 0.0f}, {1.0f, 0.0f, 0.0f},
                          {0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}};
    const Transform player{{-20.0f, 0.7f, 0.0f}, {0.25f, 0.7f, 0.25f}};
    renderer_.setVolumetricLighting(false);
    renderer_.setPostEffects({false, false, true});
    const auto capture = [&](bool normals, bool uniformRoughness) {
        renderer_.setMaterialComparison(normals, uniformRoughness);
        ++scene.frame;
        renderer_.pollLightProbes(scene);
        renderer_.drawLitScene(width, height, view, scene, player, false, {}, {}, {}, {});
        std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        return pixels;
    };
    const auto authored = capture(true, false);
    const auto flat = capture(false, false);
    const auto matte = capture(false, true);
    int marbleChanged = 0;
    int brassChanged = 0;
    for (int y = height / 2 - 65; y < height / 2 + 65; ++y) {
        for (int x = width / 2 - 145; x < width / 2 + 145; ++x) {
            const std::size_t p = (static_cast<std::size_t>(y) * width + x) * 4;
            if (x < width / 2) {
                marbleChanged += std::abs(static_cast<int>(authored[p + 1]) - flat[p + 1]) >= 4;
            } else {
                brassChanged += std::abs(static_cast<int>(flat[p]) - matte[p]) >= 4;
            }
        }
    }
    std::printf("Material comparison pixels: marble normal map %d, brass roughness %d.\n",
                marbleChanged, brassChanged);
    if (marbleChanged < 120 || brassChanged < 120) {
        throw std::runtime_error("M18 test failed: normal mapping or roughness did not change the rendered surface");
    }

    CharacterMotion motion;
    for (int tick = 0; tick < 18; ++tick) motion.step(0.042f, false, static_cast<float>(fixedStep));
    const auto walking = motion.pose();
    motion.step(0.0f, true, static_cast<float>(fixedStep));
    const auto blend = motion.pose();
    for (int tick = 0; tick < 42; ++tick) motion.step(0.0f, true, static_cast<float>(fixedStep));
    const auto crouched = motion.pose();
    const auto up = characterParts({}, 0.0f, 1.4f, walking, false);
    const auto down = characterParts({}, 0.0f, 1.4f, crouched, false);
    if (walking.stride < 0.70f || blend.crouch <= 0.0f || blend.crouch >= 0.40f ||
        crouched.crouch < 0.95f || crouched.stride > 0.02f ||
        up[3].transform.center.y - down[3].transform.center.y < 0.30f ||
        std::abs(up[5].pitch - up[10].pitch) < 0.10f) {
        throw std::runtime_error("M18 test failed: gait and crouch were not continuously articulated");
    }
    std::printf("Walking stride %.2f, first crouch blend %.2f, settled crouch %.2f. Gameplay probes identical.\n",
                walking.stride, blend.crouch, crouched.crouch);
}

}

// Standalone audit driver linked with the existing Release objects, excluding main.cpp.
// GCC grants access to the same Application fixtures used by CTest only in this TU.
#include "../src/app/Application.hpp"

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

using namespace umbra;

namespace {
constexpr double step = 1.0 / 60.0;
constexpr int width = 1920;
constexpr int height = 1080;
GLuint sceneProgram, activeProgram, artFramebuffer;
unsigned int surfaceDraws, allDraws;
bool measuring, inArtShadow;
std::array<GLuint, 2> artTimers{};
PFNGLUSEPROGRAMPROC useProgram;
PFNGLBINDFRAMEBUFFERPROC bindFramebuffer;

void APIENTRY recordProgram(GLuint program) {
    activeProgram = program;
    useProgram(program);
}

void APIENTRY recordFramebuffer(GLenum target, GLuint framebuffer) {
    if (measuring && target == GL_FRAMEBUFFER) {
        if (!inArtShadow && framebuffer == artFramebuffer) {
            glQueryCounter(artTimers[0], GL_TIMESTAMP);
            inArtShadow = true;
        } else if (inArtShadow && framebuffer != artFramebuffer) {
            glQueryCounter(artTimers[1], GL_TIMESTAMP);
            inArtShadow = false;
        }
    }
    bindFramebuffer(target, framebuffer);
}

double artMilliseconds() {
    GLuint64 start, end;
    glGetQueryObjectui64v(artTimers[0], GL_QUERY_RESULT, &start);
    glGetQueryObjectui64v(artTimers[1], GL_QUERY_RESULT, &end);
    return double(end - start) / 1e6;
}

void countDraw() {
    ++allDraws;
    if (activeProgram == sceneProgram) ++surfaceDraws;
}

float planar(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }
Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}
Vec3 unit(Vec3 a) {
    const float n = std::hypot(a.x, a.y, a.z);
    return {a.x/n, a.y/n, a.z/n};
}

struct Shot {
    const char* name;
    Vec3 eye, focus, feet;
    float yaw;
};
constexpr Shot shots[] = {
    {"01-courtyard", {0, 2.05f, 13.20f}, {0, 1.55f, 6.8f}, {0, 0, 9.65f}, 3.14159f},
    {"02-reception", {1.35f, 1.85f, 5.65f}, {3.35f, 1.35f, 1.5f}, {2.1f, 0, 3.0f}, 3.14159f},
    {"03-workshop", {12.75f, 1.80f, 3.8f}, {11.75f, 1.25f, -7.6f}, {12.65f, 0, -0.1f}, 3.14159f},
    {"04-display", {3.2f, 1.9f, -0.6f}, {4.4f, 1.35f, -4.8f}, {4.0f, 0, -3.4f}, 3.14159f},
    {"05-gallery-top", {0, 12.5f, -3.15f}, {0, 0, -3.15f}, {3.6f, 0, -2.1f}, 3.14159f},
    {"06-loading", {6.85f, 2.10f, -8.35f}, {-3.5f, 1.1f, -9.6f}, {3.9f, 0, -8.7f}, -1.5708f}
};

CameraView camera(const Shot& shot) {
    const Vec3 forward = unit({shot.focus.x - shot.eye.x, shot.focus.y - shot.eye.y, shot.focus.z - shot.eye.z});
    const Vec3 referenceUp = shot.eye.x == shot.focus.x && shot.eye.z == shot.focus.z
        ? Vec3{0, 0, -1} : Vec3{0, 1, 0};
    const Vec3 right = unit(cross(forward, referenceUp));
    return {shot.eye, right, cross(right, forward), forward};
}

void rawFrame(const std::filesystem::path& path) {
    // Same BGRA framebuffer readback as the existing M22/M23 fixtures.
    std::vector<unsigned char> pixels(width * height * 4);
    glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels.data());
    std::ofstream output(path, std::ios::binary);
    if (!output.write(reinterpret_cast<const char*>(pixels.data()), pixels.size()))
        throw std::runtime_error("Cannot save " + path.string());
}

void measureHud(std::ostream& csv, const char* shot, const std::string& text) {
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) throw std::runtime_error("Cannot create HUD measurement context");
    std::istringstream lines(text);
    std::string line;
    for (int i = 0; std::getline(lines, line); ++i) {
        const auto font = CreateFontA(i == 0 ? -34 : -23, 0, 0, 0, i == 0 ? FW_BOLD : FW_NORMAL,
                                      FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                      CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
        const auto previous = SelectObject(dc, font);
        SIZE size{};
        const BOOL measured = GetTextExtentPoint32A(dc, line.data(), static_cast<int>(line.size()), &size);
        SelectObject(dc, previous);
        DeleteObject(font);
        if (!measured) {
            DeleteDC(dc);
            throw std::runtime_error("Cannot measure HUD text");
        }
        csv << shot << ',' << i << ',' << size.cx << ",616," << std::max(0L, size.cx - 616)
            << ",\"" << line << "\"\n";
    }
    DeleteDC(dc);
}

void capture(Application& app, const std::filesystem::path& output) {
    std::ofstream hud(output / "hud.csv");
    if (!hud) throw std::runtime_error("Cannot open HUD CSV");
    hud << "shot,line,text_width_px,available_px,overflow_px,text\n";
    for (const auto& shot : shots) {
        InputActions reset;
        reset.resetScene = true;
        app.advance(step, reset);
        app.player_.spawn(shot.feet, shot.yaw);
        auto view = camera(shot);
        const auto player = app.playerTransform();
        const auto render = [&](const char* variant) {
            auto scene = app.world_.snapshot();
            app.addFlashlights(scene.lights);
            app.addMonitorLights(scene.lights);
            app.playerExposure_.update(scene, player, app.renderer_.pollLightProbes(scene));
            app.renderer_.drawLitScene(width, height, view, scene, player, false, app.guards_, {},
                app.world_.transform(app.world_.definition().objective), app.world_.definition().exit,
                app.sceneOverlay(scene, player));
            if (std::string(variant) == "baseline") {
                app.drawSessionPanel(width, height);
                measureHud(hud, shot.name, app.panel_.previousText_);
            }
            rawFrame(output / (std::string(shot.name) + "-" + variant + ".bgra"));
        };
        render("baseline");
        render("scene");
        view.hidePlayer = true;
        render("no-player");
        view.hidePlayer = false;
        PostEffects effects;
        effects.bloom = false;
        app.renderer_.setPostEffects(effects);
        render("no-bloom");
        app.renderer_.setPostEffects({});
        app.renderer_.setVolumetricLighting(false);
        render("no-volume");
        app.renderer_.setVolumetricLighting(true);
        if (&shot == &shots[0]) {
            for (int i = 0; i < 29; ++i) app.playerMotion_.step(0.05f, false, float(step));
            render("stride");
        }
    }
}

struct Replay {
    Application& app;
    std::ostream& out;
    bool benchmark;
    int tick = 0;
    double distance = 0, draggingDistance = 0;
    int moving = 0, dragging = 0, stationary = 0;
    float peak = 0;
    const char* label = "";

    void play(const InputActions& input = {}) {
        if (!app.session_.playing()) return;
        const auto begin = std::chrono::steady_clock::now();
        const auto before = app.player_.position();
        app.advance(step, input);
        const auto after = app.player_.position();
        const bool held = app.grab_.held().has_value();
        const float moved = planar(before, after);
        distance += moved;
        if (moved > 0.0001f) {
            if (held) { ++dragging; draggingDistance += moved; }
            else ++moving;
        } else {
            ++stationary;
        }
        for (const auto& guard : app.guards_) peak = std::max(peak, guard.alert());
        for (const auto& monitor : app.monitors_) peak = std::max(peak, monitor.alert());

        surfaceDraws = allDraws = 0;
        double ms = 0, shadows = 0, art = 0;
        ShadowStats shadowStats{};
        if (benchmark) {
            measuring = true;
            app.drawFrame(width, height);
            app.drawSessionPanel(width, height);
            glFinish();
            ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
            measuring = false;
            shadowStats = app.renderer_.shadowStats();
            shadows = app.renderer_.shadowGpuMilliseconds().value_or(-1.0);
            art = artMilliseconds();
        }
        ++tick;
        out << tick << ',' << label << ',' << after.x << ',' << after.z << ',' << moved << ','
            << distance << ',' << held << ',' << int(app.session_.state()) << ',' << peak << ','
            << app.monitors_.front().remaining() << ',' << surfaceDraws << ',' << allDraws << ','
            << shadowStats.updated << ',' << shadowStats.reused << ',' << ms << ',' << shadows << ',' << art;
        for (const auto& guard : app.guards_) out << ',' << guard.alert();
        for (const auto& monitor : app.monitors_) out << ',' << monitor.alert();
        out << '\n';
    }

    void walk(float x, float forward, int ticks, bool crouch = false) {
        InputActions input;
        input.strafe = x;
        input.forward = forward;
        input.crouch = crouch;
        for (int i = 0; i < ticks; ++i) play(input);
    }

    void reach(float x, float z, bool crouch = false) {
        const Vec3 target{x, 0, z};
        for (int i = 0; i < 650 && app.session_.playing(); ++i) {
            const auto feet = app.player_.position();
            const float remaining = planar(feet, target);
            if (remaining < 0.006f) return;
            const float stride = (crouch ? 1.5f : 3.0f) * float(step);
            InputActions input;
            const float scale = 1.0f / std::max(stride, remaining);
            input.strafe = (x - feet.x) * scale;
            input.forward = (feet.z - z) * scale;
            input.crouch = crouch;
            play(input);
            if (planar(feet, app.player_.position()) < 0.0001f) break;
        }
        const auto feet = app.player_.position();
        throw std::runtime_error(std::string(label) + ": cannot reach target from " +
            std::to_string(feet.x) + ", " + std::to_string(feet.z));
    }

    void interact() {
        InputActions input;
        input.interact = true;
        play(input);
    }

    void require(bool success, const char* message) {
        if (!success) throw std::runtime_error(std::string(label) + ": " + message);
    }

    void distract(int maxWait) {
        InputActions toss;
        toss.throwDecoy = true;
        toss.lookX = 245.0f;
        play(toss);
        InputActions face;
        face.lookX = -toss.lookX;
        play(face);
        for (int i = 0; i < maxWait && app.session_.playing(); ++i) {
            if (app.guards_[2].investigatingDecoy()) return;
            play();
        }
    }
};

void workshopReference(Replay& replay) {
    replay.label = "courtyard_crossing";
    replay.walk(0, 1, 136);
    replay.label = "staff_door_out";
    replay.walk(1, 0, 263);
    replay.label = "workshop_patrol_out";
    replay.walk(0, 1, 103);
    replay.walk(-1, 0, 50);
    replay.walk(0, 1, 122);
    replay.walk(1, 0, 19);
    replay.walk(0, 1, 76);
    replay.label = "case_release";
    replay.interact();
    replay.require(replay.app.caseOpen_, "case stayed closed");
    replay.label = "workshop_patrol_back";
    replay.walk(0, -1, 76);
    replay.walk(-1, 0, 19);
    replay.walk(0, -1, 122);
    replay.walk(1, 0, 50);
    replay.walk(0, -1, 103);
    replay.label = "staff_door_back";
    replay.walk(-1, 0, 263);
}

void reference(Replay& replay) {
    workshopReference(replay);
    replay.label = "lookout_decoy";
    replay.distract(90);
    replay.label = "monitor_switch";
    replay.walk(1, 0, 67);
    replay.interact();
    replay.require(!replay.app.monitors_.front().active(), "did not suspend monitor");
    replay.label = "monitor_arch";
    replay.walk(0, 1, 104);
    replay.label = "exhibit";
    replay.walk(1, 0, 21);
    replay.walk(0, 1, 70);
    replay.interact();
    replay.require(replay.app.session_.carrying(), "did not collect exhibit");
    replay.label = "cover_grab";
    replay.walk(-1, 0, 22);
    replay.walk(0, 1, 103);
    replay.interact();
    replay.require(replay.app.grab_.held() == static_cast<ObjectId>(54), "did not grab cover");
    replay.label = "cover_cross";
    replay.walk(-1, 0, 230);
    replay.interact();
    replay.label = "exit";
    replay.walk(-1, 0, 22);
}

// Candidate waypoints follow the same mandatory interactions. See audit report for
// the search bounds, successful variants and distinction from a global optimum.
void shortened(Replay& replay, float door, float switchX, float rail, int wait) {
    replay.label = "courtyard_crossing";
    replay.reach(0, 6.0f);
    replay.label = "staff_door_out";
    replay.reach(7.32f, door);
    replay.reach(8.38f, door);
    replay.label = "workshop_patrol_out";
    replay.reach(11.10f, 3.25f);
    replay.reach(12.65f, 2.05f);
    replay.reach(12.65f, 0.92f);
    replay.reach(10.65f, -0.5f);
    replay.reach(10.55f, -6.60f);
    replay.reach(10.55f, -8.30f);
    replay.reach(11.20f, -9.17f);
    replay.label = "case_release";
    replay.interact();
    replay.require(replay.app.caseOpen_, "case stayed closed");
    replay.label = "workshop_patrol_back";
    replay.reach(10.55f, -8.30f);
    replay.reach(10.55f, -6.60f);
    replay.reach(10.65f, -0.5f);
    replay.reach(12.65f, 0.92f);
    replay.reach(12.65f, 2.05f);
    replay.reach(11.10f, 3.25f);
    replay.label = "staff_door_back";
    replay.reach(8.38f, door);
    replay.reach(7.32f, door);
    replay.label = "lookout_decoy";
    for (int i = 0; i < wait; ++i) replay.play();
    replay.label = "monitor_switch";
    replay.reach(switchX, 5.2f);
    replay.interact();
    replay.require(!replay.app.monitors_.front().active(), "did not suspend monitor");
    replay.label = "monitor_arch";
    replay.reach(3.35f, 5.2f);
    replay.reach(3.25f, 1.06f);
    replay.label = "exhibit";
    replay.reach(4.4f, -3.45f);
    replay.interact();
    replay.require(replay.app.session_.carrying(), "did not collect exhibit");
    replay.label = "cover_grab";
    replay.reach(3.45f, -5.95f);
    replay.reach(3.45f, -8.65f);
    replay.interact();
    replay.require(replay.app.grab_.held() == static_cast<ObjectId>(54), "did not grab cover");
    replay.label = "cover_cross";
    replay.walk(-1, 0, static_cast<int>(std::lround((3.45f - rail) / 0.03f)));
    replay.interact();
    replay.label = "exit";
    replay.walk(-1, 0, 50);
}
}

extern "C" {
void APIENTRY __real_glDrawArrays(GLenum, GLint, GLsizei);
void APIENTRY __real_glDrawElements(GLenum, GLsizei, GLenum, const void*);
void APIENTRY __wrap_glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    countDraw();
    __real_glDrawArrays(mode, first, count);
}
void APIENTRY __wrap_glDrawElements(GLenum mode, GLsizei count, GLenum type, const void* indices) {
    countDraw();
    __real_glDrawElements(mode, count, type, indices);
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 4) throw std::runtime_error("usage: museum-audit MODE OUTPUT ROUTE");
        const std::string mode = argv[1], route = argv[3];
        const std::filesystem::path output = argv[2];
        Application app(RunMode::Milestone19Test);
        auto* window = app.window_.handle();
        glfwSetWindowSize(window, width, height);
        int w = 0, h = 0;
        glfwGetFramebufferSize(window, &w, &h);
        if (w != width || h != height) throw std::runtime_error("1080p framebuffer unavailable");
        std::cout << glGetString(GL_RENDERER) << " | " << glGetString(GL_VERSION) << '\n';
        InputActions start;
        start.confirm = true;
        app.advance(step, start);
        if (mode == "shots") { capture(app, output); return 0; }
        if (mode == "benchmark") {
            useProgram = __glewUseProgram;
            __glewUseProgram = recordProgram;
            bindFramebuffer = __glewBindFramebuffer;
            __glewBindFramebuffer = recordFramebuffer;
            sceneProgram = app.renderer_.shader_.handle_;
            artFramebuffer = app.renderer_.artMoonShadow_.framebuffer_;
            glGenQueries(static_cast<GLsizei>(artTimers.size()), artTimers.data());
            for (int i = 0; i < 90; ++i) {
                app.drawFrame(width, height);
                app.drawSessionPanel(width, height);
            }
            glFinish();
        }
        std::ofstream csv(output / (mode + "-" + route + ".csv"));
        if (!csv) throw std::runtime_error("Cannot open audit CSV");
        csv << "tick,section,x,z,moved_m,distance_m,held,state,peak_alert,offline_s,scene_draws,"
               "all_draws,shadow_updated,shadow_reused,frame_ms,shadow_main_ms,shadow_art_ms";
        for (const auto& guard : app.guards_) csv << ",guard_" << guard.id();
        for (const auto& monitor : app.monitors_) csv << ",monitor_" << monitor.definition().id;
        csv << '\n';
        Replay replay{app, csv, mode == "benchmark"};
        if (route == "search") {
            csv.close();
            csv.open(output / "route-search.csv");
            csv << "door_z,switch_x,release_x,wait_ticks,escaped,distance_m,ticks,peak_alert,error\n";
            for (float door : {4.65f, 4.90f, 5.15f}) {
                for (float switchX : {3.35f, 4.4f, 4.9f}) {
                    for (float rail : {-3.15f, -2.75f, -2.35f, -1.95f}) {
                        for (int wait : {0, 20, 40}) {
                            InputActions reset;
                            reset.resetScene = true;
                            app.advance(step, reset);
                            std::ostringstream trace;
                            Replay candidate{app, trace, false};
                            std::string error;
                            try {
                                shortened(candidate, door, switchX, rail, wait);
                            } catch (const std::runtime_error& failure) { error = failure.what(); }
                            const bool escaped = app.session_.state() == SessionState::Escaped;
                            csv << door << ',' << switchX << ',' << rail << ',' << wait << ',' << escaped
                                << ',' << candidate.distance << ',' << candidate.tick << ',' << candidate.peak
                                << ",\"" << error << "\"\n";
                        }
                    }
                }
            }
            return 0;
        }
        if (route == "reference") reference(replay);
        else shortened(replay, 4.9f, 4.4f, -2.75f, 0);
        replay.require(app.session_.state() == SessionState::Escaped, "did not escape");
        std::cout << "Escaped: " << replay.distance << " m; moving " << replay.moving * step
                  << " s; dragging " << replay.draggingDistance << " m / " << replay.dragging * step
                  << " s; stationary " << replay.stationary * step << " s; total "
                  << app.session_.elapsed() << " s; peak alert " << replay.peak << '\n';
        if (mode == "benchmark") glDeleteQueries(static_cast<GLsizei>(artTimers.size()), artTimers.data());
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

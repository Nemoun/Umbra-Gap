#pragma once

// Included by museum-audit.cpp after both route drivers.
namespace umbra {
namespace {
void checkFeature(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error("Feature audit: " + message);
}

struct FeatureFrame {
    std::vector<unsigned char> rgb;
    std::array<float, 3> cpu, gpu;
    int updated, reused;
};

FeatureFrame captureFeature(Application& app) {
    // No simulation step between draws. Read back the probes of this exact frame.
    app.drawFrame(width, height);
    FeatureFrame result;
    result.rgb.resize(width * height * 3);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, result.rgb.data());
    app.drawFrame(width, height);
    const auto& sample = app.playerExposure_.comparison();
    checkFeature(sample && sample->gpu.frame + 1 == app.playerExposure_.frame_ &&
                 app.playerExposure_.usesGpu(), "missing GPU sample");
    result.cpu = sample->cpu.points;
    result.gpu = sample->gpu.exposures.front().points;
    result.updated = app.renderer_.shadowStats().updated;
    result.reused = app.renderer_.shadowStats().reused;
    checkFeature(glGetError() == GL_NO_ERROR, "OpenGL readback");
    return result;
}

int changedPixels(const FeatureFrame& base, const FeatureFrame& other) {
    checkFeature(base.cpu == other.cpu && base.gpu == other.gpu, "visual toggle changed probes");
    int count = 0;
    for (std::size_t i = 0; i < base.rgb.size(); i += 3) {
        if (!std::equal(base.rgb.begin() + i, base.rgb.begin() + i + 3, other.rgb.begin() + i)) ++count;
    }
    return count;
}

void checkRestart(Application& app) {
    checkFeature(app.session_.playing() && !app.session_.carrying() && !app.caseOpen_ && !app.grab_.held() &&
                 !app.session_.detectedBy() && app.session_.elapsed() == 0 &&
                 planar(app.player_.position(), app.world_.definition().playerSpawn.position) == 0, "restart");
}

void verifyReplayRestart(Application& app) {
    checkFeature(app.session_.state() == SessionState::Escaped, "escape");
    InputActions retry;
    retry.confirm = true;
    app.advance(step, retry);
    checkRestart(app);
}

void runFeatureAudit(Application& app, const std::filesystem::path& output) {
    const bool v2 = app.playingV2();
    const std::string version = v2 ? "v2" : "v1";
    using Key = bool InputActions::*;
    auto press = [&](Key key, double dt = 0) {
        InputActions input;
        input.*key = true;
        app.advance(dt, input);
    };
    checkFeature(app.session_.state() == SessionState::Title, "title");
    press(&InputActions::confirm);
    if (v2) {
        checkFeature(app.titleMenu_.briefing() && !app.session_.playing(), "mission briefing");
        press(&InputActions::confirm);
    }
    checkFeature(app.session_.playing(), "start");
    const auto initial = app.levelName_;
    const auto spawn = app.player_.position();
    const float crate = app.world_.transform(ObjectId::Crate).center.x;
    const bool light = app.world_.light().enabled;
    press(&InputActions::moveCrate, step);
    press(&InputActions::toggleLight, step);
    press(&InputActions::holdPatrol);
    checkFeature((app.world_.transform(ObjectId::Crate).center.x == crate) == v2 &&
                 (app.world_.light().enabled == light) == v2 && app.holdPatrol_ != v2, "B/L/F5");
    press(&InputActions::holdPatrol);
    press(&InputActions::pause);
    checkFeature(app.session_.state() == SessionState::Paused, "Esc");
    press(&InputActions::resetScene);
    checkRestart(app);
    app.session_.step(step, spawn, app.world_.definition().exit, 1,
                      DetectionSource{DetectionKind::Guard, app.guards_.front().id()});
    checkFeature(app.session_.state() == SessionState::Failed, "failure fixture");
    press(&InputActions::confirm);
    checkRestart(app);
    press(&InputActions::toggleFixedCamera);
    checkFeature(app.fixedCamera_, "C");
    press(&InputActions::togglePerspective);
    checkFeature(!app.fixedCamera_ && app.camera_.firstPerson(), "V");
    for (std::size_t i = 0; i < app.guards_.size(); ++i) {
        press(&InputActions::guardView);
        checkFeature(app.guardView_ == i, "Tab");
    }
    press(&InputActions::guardView);
    checkFeature(!app.guardView_, "Tab return");
    struct View { const char* name; Vec3 feet; float yaw; };
    const View views[] = {
        {"foyer", v2 ? Vec3{12,0,-17} : Vec3{-1.35f,0,5.65f}, v2 ? 1.57f : -.35f},
        {"gallery", v2 ? Vec3{21,0,-27} : Vec3{4,0,-1.1f}, 0},
        {"case", v2 ? Vec3{22.7f,0,-41.3f} : Vec3{3.2f,0,-2.9f}, v2 ? .785f : .56f}
    };
    struct Switch { const char* name; Key action; int pixels = 0; };
    Switch keys[] = {
        {"F1",&InputActions::toggleDebug}, {"F2",&InputActions::toggleShadowDepth},
        {"F3",&InputActions::toggleExposure}, {"F6",&InputActions::toggleShadowCaching},
        {"F7",&InputActions::toggleVolumetricLighting}, {"F8",&InputActions::toggleAmbientOcclusion},
        {"F9",&InputActions::toggleBloom}, {"F10",&InputActions::toggleToneMapping},
        {"F11",&InputActions::toggleNormalMaps}, {"F12",&InputActions::toggleRoughnessOverride},
        {"M",&InputActions::toggleMasks}, {"I",&InputActions::toggleReflections},
        {"O",&InputActions::toggleOutline}, {"K",&InputActions::toggleWallLamp}
    };
    std::ofstream csv(output / (version + "-features.csv"));
    csv << "view,key,changed_pixels,restored_diff,cpu_head,cpu_torso,cpu_feet,gpu_head,gpu_torso,gpu_feet,base_reused,reused\n";
    int totalReuse = 0;
    for (const auto& view : views) {
        app.player_.spawn(view.feet, 3.14159f - view.yaw);
        app.world_.updateRegion(view.feet);
        app.camera_.face(view.yaw);
        captureFeature(app);
        const auto base = captureFeature(app);
        for (int i = 0; i < 3; ++i)
            checkFeature(std::abs(base.cpu[i] - base.gpu[i]) < .0001f, "CPU/GPU mismatch");
        totalReuse += base.reused;
        for (auto& key : keys) {
            press(key.action);
            const auto off = captureFeature(app);
            if (key.action == &InputActions::toggleShadowCaching)
                checkFeature(off.updated == base.updated + base.reused && off.updated > 0 &&
                             !off.reused && !app.shadowCaching_, "F6");
            if (key.action == &InputActions::toggleExposure) checkFeature(app.showExposure_, "F3");
            if (key.action == &InputActions::toggleWallLamp)
                checkFeature(app.comparingWallLamps_ == v2 && app.wallLamp_ == v2, "K");
            press(key.action);
            const int diff = changedPixels(base, off);
            const int restored = changedPixels(base, captureFeature(app));
            key.pixels += diff;
            csv << view.name << ',' << key.name << ',' << diff << ',' << restored;
            for (float p : off.cpu) csv << ',' << p;
            for (float p : off.gpu) csv << ',' << p;
            csv << ',' << base.reused << ',' << off.reused << '\n';
            checkFeature(!restored, std::string(key.name) + " did not restore " + view.name);
        }
    }
    checkFeature(totalReuse > 0, "no cached shadows across views");
    csv.close();
    checkFeature(bool(csv), "CSV write");
    for (const auto& key : keys) {
        const bool visible = key.action != &InputActions::toggleExposure &&
            key.action != &InputActions::toggleShadowCaching && (v2 || key.action != &InputActions::toggleOutline);
        checkFeature((key.pixels > 0) == visible, std::string("unexpected pixel response: ") + key.name);
    }
    for (const std::string& level : {std::string("courtyard"), std::string("exhibition"), initial}) {
        press(&InputActions::switchLevel, step);
        checkFeature(app.levelName_ == level, "F4 " + level);
    }
    press(&InputActions::togglePerspective);
    checkRestart(app);
}
}
}

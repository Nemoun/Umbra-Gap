// Included by the audit driver to use the same hidden-window fixtures as v1.
namespace v2audit {
enum class Pace { Walk, Run, Crouch, Mixed };
enum class Disabled { None, Bell, Shutdown, Shadow, Drag, Lamp, Box };

struct Candidate {
    bool outer = false;
    bool box = false;
    bool retryBell = false;
    bool repeatUse = false;
    bool breakWorkLight = false;
    int seed = 0;
    float phase = 0;
    float edge = 0;
    Pace pace = Pace::Walk;
    Disabled disabled = Disabled::None;
};

struct Detection {};
struct Stalled : std::runtime_error { using std::runtime_error::runtime_error; };
Vec3 at(float x, float north) { return {x, 0, -north}; }

struct PatrolCrossing {
    unsigned guard;
    Vec3 waitHere;
    std::vector<Vec3> path;
};

const PatrolCrossing patrolCrossings[]{
    {101, at(-18.4f, 3.9f), {at(-14.4f, 1.2f), at(-4, 1.2f)}},
    {104, at(23.2f, 13.75f), {at(23.2f, 17.8f), at(27.8f, 18), at(30, 18), at(30, 15.4f)}},
    {102, at(37.35f, 23.05f), {at(34.90f, 23.05f), at(34.90f, 24.70f), at(37.12f, 24.70f),
        at(37.12f, 31.52f), at(34.5f, 31.52f)}},
};

float patrolPeriod(const GuardRoute& route) {
    float length = 0;
    for (std::size_t i = 0; i < route.waypoints.size(); ++i) {
        length += planar(route.waypoints[i], route.waypoints[(i + 1) % route.waypoints.size()]);
    }
    return length / 1.1f;
}

struct PatrolSample {
    bool detected = false;
    float peak = 0;
};

PatrolSample predictPatrol(Application& app, GuardAI guard, NoiseActions noise, Vec3 feet,
                           const std::vector<Vec3>& path, int waitTicks) {
    const auto* region = app.world_.region();
    auto lights = app.activeLights(region, feet);
    PlayerController player;
    player.spawn(feet, app.player_.yaw());
    CharacterMotion motion;
    for (std::size_t i=0; i<app.guards_.size(); ++i)
        if (app.guards_[i].id()==guard.id()) motion = app.guardMotions_[i];
    PatrolSample result;
    const auto frame = [&](Vec3 delta) {
        const auto before = player.position();
        player.step(delta, false, false, float(step), app.collision_);
        const auto pos = player.position();
        if (const auto* next = app.world_.regionAt(pos)) region = next;
        lights = app.activeLights(region, pos);
        const Transform pose{{pos.x, .7f, pos.z}, {.26f, .7f, .22f}, player.yaw()};
        for (auto& light : lights) if (light.id == guard.id()) light = *guard.flashlight(motion.pose());
        const float exposure = sampleCpuExposure(lights, app.collision_, pose).total();
        guard.stepStyled(motion, float(step), pose, exposure, app.collision_, false,
            StepSounds{std::nullopt, noise.footsteps(before, pos, false, false)});
        result.peak = std::max(result.peak, guard.alert());
        result.detected = guard.detected();
    };
    for (int i = 0; i < waitTicks && !result.detected; ++i) frame({});
    for (const Vec3 target : path) {
        for (int i = 0; i < 600 && !result.detected; ++i) {
            const float remaining = planar(player.position(), target);
            if (remaining < .001f) break;
            const auto pos = player.position();
            const float scale = 1 / std::max(remaining, float(step) * 3.f);
            frame({(target.x - pos.x) * scale, 0, (target.z - pos.z) * scale});
            if (planar(pos, player.position()) < .00008f) throw Stalled("patrol fixture intersects geometry");
        }
    }
    return result;
}

struct Walkthrough {
    Application& app;
    Candidate candidate;
    std::ostream* trace = nullptr;
    bool render = false;
    const char* section = "start";
    int ticks = 0;
    double distance = 0;
    double footDistance = 0;
    double loadingDistance = 0;
    float closestX = 0;
    float closestN = 0;

    void begin() {
        InputActions start;
        start.confirm = true;
        app.advance(step, start);
        if (app.titleMenu_.briefing()) app.advance(step, start);
        start = {};
        start.resetScene = true;
        app.advance(step, start);
        for (auto& guard : app.guards_) {
            guard.advancePatrol(candidate.phase + (candidate.seed ? (candidate.seed * (guard.id() % 5 + 1) % 31) * .25f : 0));
        }
    }

    void play(InputActions input = {}) {
        if (!app.session_.playing()) return;
        if (++ticks > 60 * 210) throw Stalled("simulation exceeded 210 s");
        const auto from = app.player_.position();
        const auto held = app.grab_.held();
        if (candidate.disabled == Disabled::Bell) input.throwDecoy = false;
        if (input.interact && !held) {
            if (app.switchTarget()) input.interact = candidate.disabled != Disabled::Shutdown;
            else if (!app.caseSwitchInReach() && !app.canCollectExhibit()) {
                const auto target = app.grab_.target(app.world_, app.collision_, from);
                const auto off = candidate.disabled;
                if (((off == Disabled::Shadow || off == Disabled::Lamp) && target == ObjectId::LampStand) ||
                    ((off == Disabled::Shadow || off == Disabled::Box) && target == ObjectId::Crate) ||
                    (off == Disabled::Drag && target == static_cast<ObjectId>(54))) input.interact = false;
            }
        }
        const auto start = std::chrono::steady_clock::now();
        app.advance(step, input);
        double ms = 0;
        surfaceDraws = allDraws = 0;
        decorationDraws = decorationInstances = 0;
        if (render) {
            app.drawFrame(width, height);
            app.drawSessionPanel(width, height);
            glFinish();
            ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
        const auto to = app.player_.position();
        const float move = planar(from, to);
        distance += move;
        if (!held) footDistance += move;
        if (held == static_cast<ObjectId>(54)) loadingDistance += move;
        closestX = to.x;
        closestN = -to.z;
        if (trace) {
            *trace << ticks << ',' << section << ',' << to.x << ',' << -to.z << ',' << ms << ',' << surfaceDraws
                   << ',' << allDraws << ',' << int(app.session_.state()) << ',' << (held ? static_cast<unsigned>(*held) : 0);
            for (const auto& guard : app.guards_) *trace << ',' << guard.alert();
            for (const auto& monitor : app.monitors_) *trace << ',' << monitor.alert();
            const auto& comparison = app.playerExposure_.comparison();
            *trace << ',' << (comparison ? comparison->cpu.total() : -1.f)
                   << ',' << (comparison ? comparison->gpu.exposures[0].total() : -1.f);
            *trace << ',' << decorationDraws << ',' << decorationInstances << '\n';
        }
        if (app.session_.state() == SessionState::Failed) throw Detection{};
    }

    void wait(float seconds) {
        for (int i = 0; i < std::lround(seconds / step); ++i) play();
    }

    void go(float x, float north, Pace pace = Pace::Walk) {
        const Vec3 target = at(x, north);
        int stuck = 0;
        for (int i = 0; i < 2500 && app.session_.playing(); ++i) {
            const auto from = app.player_.position();
            const float remaining = planar(from, target);
            if (remaining < .001f) return;
            const Pace gait = pace == Pace::Mixed ? (i / 24 % 2 == 0 ? Pace::Run : Pace::Crouch) : pace;
            const float speed = gait == Pace::Run ? 5.f : gait == Pace::Crouch ? 1.5f : 3.f;
            app.camera_.face(std::atan2(target.x - from.x, from.z - target.z));
            InputActions input;
            input.forward = std::min(1.f, remaining / (speed * float(step)));
            input.sprint = gait == Pace::Run;
            input.crouch = gait == Pace::Crouch;
            play(input);
            if (planar(from, app.player_.position()) < .00008f) {
                if (++stuck == 8) break;
            } else {
                stuck = 0;
            }
        }
        if (!app.session_.playing()) return;
        throw Stalled(std::string(section) + " cannot reach " + std::to_string(x) + "/" + std::to_string(north));
    }

    void use(int count = 1) {
        InputActions input;
        input.interact = true;
        for (int i = 0; i < count; ++i) { play(input); if (i + 1 < count) wait(.12f); }
    }

    void toss(float x, float north) {
        const auto from = app.player_.position();
        app.camera_.face(std::atan2(x - from.x, north + from.z));
        InputActions input;
        input.throwDecoy = true;
        play(input);
    }

    void drag(unsigned entity, float destination) {
        if (app.grab_.held() != static_cast<ObjectId>(entity)) throw Stalled("cannot grab " + std::to_string(entity));
        constexpr float stride = 1.8f * float(step);
        for (int i = 0; i < 920; ++i) {
            const float start = app.world_.transform(static_cast<ObjectId>(entity)).center.x;
            const float offset = destination - start;
            if (std::abs(offset) < .002f) { use(); return; }
            app.camera_.face(std::copysign(1.570796326f, offset));
            InputActions input;
            input.forward = std::min(1.f, std::abs(offset) / stride);
            play(input);
            if (std::abs(app.world_.transform(static_cast<ObjectId>(entity)).center.x - start) < .0001f)
                throw Stalled("blocked track " + std::to_string(entity));
        }
        throw Stalled("track exceeded allotted ticks");
    }

    void crossPatrol(const PatrolCrossing& crossing) {
        const auto current = [&]() -> const GuardAI& {
            return *std::find_if(app.guards_.begin(), app.guards_.end(),
                [&](const GuardAI& guard) { return guard.id() == crossing.guard; });
        };
        const int limit = static_cast<int>(std::ceil(patrolPeriod(current().route_) * 4)) + 1;
        for (int i = 0; i < limit; ++i) {
            const auto expected = predictPatrol(app, current(), app.noises_, app.player_.position(), crossing.path, 0);
            if (!expected.detected && expected.peak < .72f) {
                for (const auto point : crossing.path) go(point.x, -point.z);
                return;
            }
            wait(.25f);
        }
        throw Stalled("no readable patrol opening");
    }

    void run() {
        const auto& c = candidate;
        if (c.disabled == Disabled::Lamp && !c.box) throw Stalled("disabled lamp combination");
        if (c.disabled == Disabled::Box && c.box) throw Stalled("disabled box combination");
        const auto lane = [&](Disabled gate) {
            return c.disabled == gate || c.disabled == Disabled::None ? c.edge : 0.f;
        };
        const auto gait = [&](Disabled gate) {
            return c.disabled == gate || c.disabled == Disabled::None ? c.pace : Pace::Walk;
        };
        section = "A-patrol";
        go(-18.4f, 3.9f);
        crossPatrol(patrolCrossings[0]);
        go(5, 3.55f);
        section = "A-gate";
        if (c.disabled != Disabled::Bell) {
            if (c.retryBell) { toss(2, 1); wait(1.0f); }
            toss(3.35f, 7.4f);
            wait(.82f);
        }
        go(7.6f, .63f);
        go(8.82f, .63f);
        go(9.8f + lane(Disabled::Bell), 1.60f);
        go(9.8f + lane(Disabled::Bell), 11.55f, gait(Disabled::Bell));
        section = "B-C";
        go(11.3f, 16.55f);
        go(12.7f, 17);
        section = "C-patrol";
        go(15.95f, 16.6f);
        go(15.95f, 13.75f);
        go(23.2f, 13.75f);
        crossPatrol(patrolCrossings[1]);
        section = "D-approach";
        go(35.5f, 15.10f);
        section = "D-F";
        use(c.repeatUse ? 3 : 1);
        go(35.5f + lane(Disabled::Shutdown), 16.75f, gait(Disabled::Shutdown));
        go(35.5f + lane(Disabled::Shutdown), 22.84f, gait(Disabled::Shutdown));
        section = "F-patrol";
        go(37.35f, 23.05f, Pace::Crouch);
        if (c.breakWorkLight) {
            go(34.90f, 23.05f, Pace::Crouch);
            const auto& lights = app.world_.regionalLights();
            const auto lamp = std::find_if(lights.begin(), lights.end(),
                [](const SceneLight& light) { return light.id == 311; });
            if (lamp == lights.end() || !lamp->breakableFixture) throw Stalled("work light has no target");
            const auto target = app.world_.transform(*lamp->breakableFixture).center;
            const auto feet = app.player_.position();
            const float dx = target.x - feet.x, dz = target.z - feet.z;
            app.camera_.face(std::atan2(dx, -dz));
            InputActions aim;
            aim.togglePerspective = !app.camera_.firstPerson();
            aim.lookY = (-std::atan2(target.y - 1.3f, std::hypot(dx, dz)) - app.camera_.pitch_) / .003f;
            play(aim);
            if (!app.aimedLamp()) throw Stalled("cannot aim at the work light");
            InputActions q;
            q.throwDecoy = true;
            play(q);
            for (int i = 0; i < 90 && !lamp->broken; ++i) play();
            if (!lamp->broken) throw Stalled("work light was not hit");
            InputActions returnToThirdPerson;
            returnToThirdPerson.togglePerspective = true;
            play(returnToThirdPerson);
        }
        crossPatrol(patrolCrossings[2]);
        section = "F-observation";
        go(29.45f, 31.52f);
        go(29.45f, 42.5f);
        go(29.8f, 42.5f);
        app.camera_.face(-1.5707963f);
        use();
        if (!app.caseOpen_) throw Stalled("workshop console did not open the case");
        go(29.45f, 42.5f);
        go(29.45f, 29.66f);
        go(26.28f, 29.66f);
        section = "G-setup";
        if (c.box && c.disabled != Disabled::Shadow) {
            go(25.23f, 29.66f);
            use();
            drag(2, 23.55f);
            go(26.27f, 29.66f);
        }
        go(26.27f, 25.46f);
        if (!c.box && c.disabled != Disabled::Shadow) {
            go(24.02f, 25.42f);
            use();
            drag(3, 26.75f);
        }
        go(24.0f, 24.25f);
        if (c.outer) {
            go(14.5f, 24.2f);
            go(14.5f, 32.38f);
            go(18.84f, 32.38f);
            go(18.84f, 26.10f);
        }
        go(21 + lane(Disabled::Shadow), 26.40f);
        section = "G-shadow";
        go(21 + lane(Disabled::Shadow), 36.58f, gait(Disabled::Shadow));
        go(17.8f, 36.58f);
        go(17.8f, 39.7f);
        section = "H-case";
        go(17.8f, 41.39f);
        go(23.8f, 41.45f);
        use();
        if (!app.session_.carrying()) throw Stalled("cannot collect the exhibit");
        go(24.77f, 41.52f);
        go(24.77f, 44.25f);
        go(24.55f, 46.75f);
        section = "I-approach";
        go(28.1f, 48.2f);
        go(31.15f, 50.22f);
        go(31.15f, 52.05f);
        go(28.1f, 52.05f);
        section = "I-cover";
        if (c.disabled == Disabled::Drag) {
            go(24.9f, 52.05f, c.pace);
            go(23.7f, 52.05f + c.edge, c.pace);
            go(4, 52.05f + c.edge, c.pace);
        } else {
            use();
            drag(54, 4);
        }
        section = "exit";
        go(2, 52.55f);
        go(-.72f, 52.55f);
        if (app.session_.state() != SessionState::Escaped) throw Stalled("exit did not settle");
    }
};

std::string_view name(Disabled disabled) {
    constexpr std::string_view values[]{"none", "bell", "shutdown", "shadow", "drag", "lamp", "box"};
    return values[static_cast<int>(disabled)];
}

Disabled readDisabled(std::string_view value) {
    for (int i = 0; i < 7; ++i) {
        const auto mechanism = static_cast<Disabled>(i);
        if (name(mechanism) == value) return mechanism;
    }
    throw std::runtime_error("Unknown disabled mechanism: " + std::string(value));
}

void traceHeader(std::ostream& out) {
    out << "tick,section,x,n,frame_ms,scene_draws,all_draws,state,held,g100,g101,g102,g103,g104,m200,m201,cpu,gpu,decoration_draws,decoration_instances\n";
}

void test(Application& app, const std::filesystem::path& output, const std::string& profile) {
    Candidate c;
    std::istringstream options(profile);
    std::string part;
    while (std::getline(options, part, ':')) {
        if (part == "outer") c.outer = true;
        else if (part == "box") c.box = true;
        else if (part == "retry") c.retryBell = true;
        else if (part == "repeat") c.repeatUse = true;
        else if (part == "work-light") c.breakWorkLight = true;
        else if (part == "no-ambient-fx") app.settings_.environment = {false,false,false,false,false,false,false,false,false,false,false};
        else if (part == "no-grade") app.settings_.environment.grading = false;
        else if (part == "no-moon-dust") app.settings_.environment.moonDust = false;
        else if (part == "no-glow") app.settings_.environment.exhibitGlow = false;
        else if (part == "no-wind") app.settings_.environment.wind = false;
        else if (part == "no-scatter") app.settings_.environment.scatter = false;
        else if (part == "no-drag-dust") app.settings_.environment.dragDust = false;
        else if (part == "run") c.pace = Pace::Run;
        else if (part == "crouch") c.pace = Pace::Crouch;
        else if (part == "mixed") c.pace = Pace::Mixed;
        else if (part.rfind("edge=", 0) == 0) c.edge = std::stof(part.substr(5));
        else if (part.rfind("phase=", 0) == 0) c.phase = std::stof(part.substr(6));
        else if (part.rfind("seed=", 0) == 0) c.seed = std::stoi(part.substr(5));
        else if (part.rfind("off=", 0) == 0) c.disabled = readDisabled(part.substr(4));
        else if (part != "inner" && part != "walk" && part != "gpu") {
            throw std::runtime_error("Unknown v2 candidate option: " + part);
        }
    }
    std::ofstream trace(output / "v2-trace.csv");
    if (!trace) throw std::runtime_error("Cannot open v2 trace");
    traceHeader(trace);
    Walkthrough replay{app, c, &trace, profile.find("gpu") != std::string::npos};
    if (replay.render) {
        useProgram = __glewUseProgram;
        __glewUseProgram = recordProgram;
        sceneProgram = app.renderer_.shader_.handle_;
    }
    replay.begin();
    std::string status = "escaped";
    try { replay.run(); }
    catch (const Detection&) { status = "detected by " + std::to_string(app.session_.detectedBy()->id); }
    catch (const Stalled& e) { status = std::string("unverified: ") + e.what(); }
    std::cout << status << " " << replay.section << " X=" << replay.closestX << " N=" << replay.closestN
              << " in " << replay.ticks * step << " s, walk=" << replay.footDistance
              << " total=" << replay.distance << " load=" << replay.loadingDistance << '\n';
}

struct SearchOptions {
    int seed = 0;
    float phase = -1;
    float phaseStep = .25f;
    std::string strategy = "all";
    std::string disabled = "all";
};

float progress(Disabled mechanism, float x, float north) {
    return mechanism == Disabled::Drag ? 28 - x : north;
}

unsigned expectedDetector(Disabled mechanism) {
    switch (mechanism) {
    case Disabled::Bell: return 103;
    case Disabled::Shutdown: return 200;
    case Disabled::Shadow: return 100;
    case Disabled::Drag: return 201;
    default: return 0;
    }
}

void search(Application& app, const std::filesystem::path& directory, const std::string& config) {
    SearchOptions options;
    std::istringstream args(config);
    if (!(args >> options.seed >> options.phase >> options.phaseStep >> options.strategy >> options.disabled)
        || options.seed < 0 || options.seed > 1000000 || options.phase < -1 || options.phaseStep < 1.0f / 60
        || options.phaseStep > .5f) throw std::runtime_error("Invalid v2 search configuration");
    constexpr std::array<std::string_view, 4> gaits{"walk", "run", "crouch", "mixed"};
    if (options.strategy != "all" && std::find(gaits.begin(), gaits.end(), options.strategy) == gaits.end())
        throw std::runtime_error("Unknown search strategy");
    const auto off = options.disabled == "all" ? Disabled::None : readDisabled(options.disabled);
    std::ofstream summary(directory / "v2-search.csv");
    if (!summary) throw std::runtime_error("Cannot write v2 search summary");
    summary << "id,disabled,route,solution,seed,phase,pace,edge,retry_q,repeat_e,result,detector,section,x,n,seconds,foot_m,load_m,detail\n";
    std::array<float, 7> nearest{};
    nearest.fill(-1e9f);
    std::array<std::string, 7> nearestProfile;
    std::array<int, 7> attempts{}, qualified{}, unverified{}, escaped{};
    int inconclusive = 0;
    int serial = 0;
    const auto execute = [&](Candidate c, bool saveControl = false) {
        const int id = ++serial;
        const int k = static_cast<int>(c.disabled);
        std::ostringstream rows;
        traceHeader(rows);
        Walkthrough replay{app, c, &rows};
        replay.begin();
        std::string result = "escaped", detail;
        unsigned detector = 0;
        try { replay.run(); }
        catch (const Detection&) {
            detector = app.session_.detectedBy()->id;
            result = detector == expectedDetector(c.disabled) ? "checkpoint_failed" : "other_detection";
        }
        catch (const Stalled& error) { result = "unverified"; detail = error.what(); }
        catch (const std::exception& error) { result = "unverified_error"; detail = error.what(); }
        if (result == "unverified" || result == "unverified_error") ++inconclusive;
        ++attempts[k];
        if (result == "escaped") ++escaped[k];
        else if (result == "checkpoint_failed") ++qualified[k];
        else ++unverified[k];
        summary << id << ',' << name(c.disabled) << ',' << (c.outer ? "outer" : "inner") << ','
                << (c.box ? "box" : "lamp") << ',' << c.seed << ',' << c.phase << ',' << gaits[static_cast<int>(c.pace)]
                << ',' << c.edge << ',' << c.retryBell << ',' << c.repeatUse << ',' << result << ',' << detector
                << ',' << replay.section << ',' << replay.closestX << ',' << replay.closestN << ',' << replay.ticks * step
                << ',' << replay.footDistance << ',' << replay.loadingDistance << ",\"" << detail << "\"\n";
        const float reach = progress(c.disabled, replay.closestX, replay.closestN);
        if (result == "checkpoint_failed" && reach > nearest[k]) {
            nearest[k] = reach;
            std::ofstream trace(directory / ("nearest-" + std::string(name(c.disabled)) + ".csv"));
            trace << rows.str();
            nearestProfile[k] = "id=" + std::to_string(id) + " X=" + std::to_string(replay.closestX)
                              + " N=" + std::to_string(replay.closestN);
        }
        if (saveControl) {
            std::ofstream trace(directory / ("control-" + std::to_string(id) + ".csv"));
            trace << rows.str();
        }
        return result == "escaped";
    };
    if (options.disabled == "all" || off == Disabled::None || off == Disabled::Lamp || off == Disabled::Box) {
        for (bool outer : {false, true}) {
            for (bool box : {false, true}) {
                if ((off == Disabled::Lamp && !box) || (off == Disabled::Box && box)) continue;
                Candidate c;
                c.outer = outer;
                c.box = box;
                c.disabled = off;
                c.seed = options.seed;
                c.phase = std::max(0.f, options.phase);
                execute(c, true);
                if (options.disabled == "all") {
                    c.disabled = box ? Disabled::Lamp : Disabled::Box;
                    execute(c, true);
                }
            }
        }
    }
    for (const auto mechanism : {Disabled::Bell, Disabled::Shutdown, Disabled::Shadow, Disabled::Drag}) {
        if (options.disabled != "all" && off != mechanism) continue;
        Candidate c;
        c.disabled = mechanism;
        c.seed = options.seed;
        c.phase = std::max(0.f, options.phase);
        const float bound = mechanism == Disabled::Bell ? 1.02f : .92f;
        for (std::size_t gait = 0; gait < gaits.size(); ++gait) {
            if (options.strategy != "all" && options.strategy != gaits[gait]) continue;
            c.pace = static_cast<Pace>(gait);
            for (int i = -3; i <= 3; ++i) {
                c.edge = i * bound / 3;
                c.retryBell = i % 2 != 0;
                c.repeatUse = i % 2 == 0;
                c.outer = i > 0;
                c.box = i < 0;
                execute(c);
            }
        }
        if (options.phase < 0) {
            c.pace = options.strategy == "all" ? Pace::Run :
                static_cast<Pace>(std::find(gaits.begin(), gaits.end(), options.strategy) - gaits.begin());
            for (float phase = 0; phase < 15.5f; phase += options.phaseStep) {
                c.phase = phase;
                c.edge = int(std::lround(phase / options.phaseStep)) % 2 ? bound : -bound;
                c.outer = false;
                c.box = c.edge < 0;
                c.retryBell = c.edge > 0;
                execute(c);
            }
        }
        // Recheck the least exposed edge at the native simulation tick.
        c.edge = mechanism == Disabled::Drag ? -.94f : bound + .015f;
        c.pace = Pace::Run;
        for (int i = -2; i <= 2; ++i) {
            c.phase = std::max(0.f, options.phase) + (i + 2) * float(step);
            execute(c);
        }
    }
    for (int i = 0; i < 7; ++i) {
        if (!attempts[i]) continue;
        std::cout << name(static_cast<Disabled>(i)) << ": candidates=" << attempts[i] << " escaped=" << escaped[i]
                  << " target failures=" << qualified[i] << " other/unverified=" << unverified[i]
                  << ' ' << nearestProfile[i] << '\n';
    }
    if (inconclusive > 0 || escaped[0] != attempts[0] || escaped[5] != attempts[5] ||
        escaped[6] != attempts[6] || escaped[1] || escaped[2] || escaped[3] || escaped[4]) {
        throw std::runtime_error("v2 search has an inconclusive candidate, failed control, or successful bypass");
    }
}

void scanWindows(Application& app, const std::filesystem::path& directory) {
    std::ofstream out(directory / "v2-windows.csv");
    out << "guard,period_s,phase_s,can_wait_full_period,can_cross,margin_050,peak\n";
    for (const auto& node : patrolCrossings) {
        const auto route = std::find_if(app.world_.definition().guards.begin(), app.world_.definition().guards.end(),
            [&](const GuardRoute& guard) { return guard.id == node.guard; });
        app.world_.updateRegion(node.waitHere);
        const float period = patrolPeriod(*route);
        int passed = 0, margins = 0, unsafe = 0;
        for (float phase = 0; phase < period; phase += .25f) {
            GuardAI guard(*route);
            guard.advancePatrol(phase);
            const auto now = predictPatrol(app, guard, {}, node.waitHere, node.path, 0);
            const auto quarter = predictPatrol(app, guard, {}, node.waitHere, node.path, 15);
            const auto half = predictPatrol(app, guard, {}, node.waitHere, node.path, 30);
            const auto waiting = predictPatrol(app, guard, {}, node.waitHere, {}, int(std::ceil(period / step)));
            const bool safe = !waiting.detected;
            const bool margin = !now.detected && !quarter.detected && !half.detected;
            passed += !now.detected;
            margins += margin;
            unsafe += !safe;
            out << node.guard << ',' << period << ',' << phase << ',' << safe << ',' << !now.detected << ','
                << margin << ',' << now.peak << '\n';
        }
        std::cout << "G" << node.guard << " period=" << period << " open=" << passed << " margins=" << margins
                  << " unsafe waits=" << unsafe << '\n';
        if (!out || !margins || unsafe) throw std::runtime_error("Patrol window acceptance failed");
    }
}

void scanMargins(Application& app, const std::filesystem::path& directory) {
    struct Band { unsigned detector; float center, width, start, end; };
    const Band bands[]{{103, 9.8f, 2.06f, 1.20f, 10.60f}, {200, 35.5f, 1.86f, 16.25f, 20.65f},
        {100, 21, 1.86f, 27.10f, 35.70f}, {201, 52.35f, 2.54f, 26.50f, 5.50f}};
    std::ofstream out(directory / "v2-margins.csv");
    out << "detector,lateral,crouch,visible_m,longest_m,uncapped_peak,margin\n";
    for (const auto& band : bands) {
        float weakest = 1e3f;
        for (int lateral = -4; lateral <= 4; ++lateral) {
            for (const bool crouch : {false, true}) {
                const float side = band.center + lateral * band.width / 8;
                const float height = crouch ? .8f : 1.4f;
                constexpr float stride = 5.f * float(step);
                int seen = 0, continuous = 0, longest = 0;
                float alert = 0, peak = 0;
                const bool transport = band.detector == 201;
                const bool monitor = band.detector >= 200;
                const float direction = transport ? -1.f : 1.f;
                for (float travel = stride; travel < std::abs(band.end - band.start) - stride; travel += stride) {
                    const float along = band.start + direction * travel;
                    const Vec3 feet = transport ? at(along, side) : at(side, along);
                    if (app.collision_.overlaps({feet, .35f, height})) continue;
                    app.world_.updateRegion(feet);
                    const Transform pose{{feet.x, height / 2, feet.z}, {.26f, height / 2, .22f}, transport ? -1.5707963f : 3.14159265f};
                    bool visible = false;
                    float rate;
                    if (monitor) {
                        auto device = *std::find_if(app.monitors_.begin(), app.monitors_.end(),
                            [&](const Monitor& entry) { return entry.definition().id == band.detector; });
                        device.step(0, pose, app.collision_);
                        visible = std::find(device.points().begin(), device.points().end(), ScanPoint::Visible) != device.points().end();
                        rate = visible ? 1.70f : -.65f;
                    } else {
                        auto guard = *std::find_if(app.guards_.begin(), app.guards_.end(),
                            [&](const GuardAI& entry) { return entry.id() == band.detector; });
                        const float exposure = sampleCpuExposure(app.activeLights(), app.collision_, pose).total();
                        guard.step(0, pose, exposure, app.collision_, true);
                        visible = guard.seesPlayer();
                        rate = visible ? .25f + .55f * exposure : -.35f;
                    }
                    seen += visible;
                    continuous = visible ? continuous + 1 : 0;
                    longest = std::max(longest, continuous);
                    alert = std::max(0.f, alert + rate * float(step));
                    peak = std::max(peak, alert);
                }
                weakest = std::min(weakest, peak - 1);
                out << band.detector << ',' << side << ',' << crouch << ',' << seen * stride
                    << ',' << longest * stride << ',' << peak << ',' << peak - 1 << '\n';
            }
        }
        std::cout << band.detector << " smallest sampled guard or monitor margin " << weakest * 100 << "%\n";
    }
}

void capture(Application& app, const std::filesystem::path& directory, bool after) {
    const Shot views[] = {
        {"gate", {9.8f, 1.72f, -1.25f}, {9.8f, 1.0f, -10.5f}, at(9.8f, 3), 0},
        {"reception", {11.2f, 1.9f, -16.7f}, {20.5f, 1.3f, -17.0f}, at(12, 17), 0},
        {"shutdown", {35.5f, 1.65f, -15.57f}, {35.5f, 1.0f, -23.2f}, at(35.5f, 20.95f), 0},
        {"workshop", {37.45f, 1.8f, -29.35f}, {35.35f, .85f, -32.25f}, at(35.5f, 31.5f), 0},
        {"gallery", {21, 1.9f, -25.85f}, {21, .8f, -34.5f}, at(21, 27), 0},
        {"loading", {29.7f, 2.1f, -53.02f}, {8, 1.0f, -51.55f}, at(29, 52), 0},
    };
    app.renderer_.setMuseumArt(false);
    app.renderer_.setPostProcessing(after);
    app.renderer_.setGeometryPreview(!after);
    app.renderer_.setVolumetricLighting(after);
    const auto render = [&](const Shot& shot, const std::string& name) {
        app.player_.spawn(shot.feet, shot.yaw);
        app.world_.updateRegion(shot.feet);
        auto view = camera(shot);
        view.hidePlayer = true;
        auto scene = app.world_.snapshot();
        scene.lights = app.activeLights();
        const auto player = app.playerTransform();
        auto overlay = app.sceneOverlay(scene, player);
        app.renderer_.drawLitScene(width, height, view, scene, player, false, app.guards_, {},
            app.world_.transform(app.world_.definition().objective), app.world_.definition().exit, overlay);
        rawFrame(directory / (name + ".bgra"));
    };
    for (const auto& shot : views) render(shot, (after ? "after_" : "before_") + std::string(shot.name));
    if (after) {
        app.monitors_[0].suspend(6);
        render(views[2], "detail_shutdown_off");
        auto lamp = app.world_.transform(ObjectId::LampStand);
        auto head = app.world_.transform(ObjectId::LampHead);
        lamp.center.x = head.center.x = 26.75f;
        app.world_.setTransform(ObjectId::LampStand, lamp);
        app.world_.setTransform(ObjectId::LampHead, head);
        render(views[4], "detail_gallery_lamp");
        lamp.center.x = head.center.x = 24.35f;
        app.world_.setTransform(ObjectId::LampStand, lamp);
        app.world_.setTransform(ObjectId::LampHead, head);
        auto crate = app.world_.transform(ObjectId::Crate);
        crate.center.x = 23.55f;
        app.world_.setTransform(ObjectId::Crate, crate);
        render(views[4], "detail_gallery_box");
    }
}

void measureCourtyardLantern(Application& app, std::ostream& out, bool after) {
    const struct { const char* name; Vec3 feet; } points[]{
        {"pool-1", at(-27, 4.95f)}, {"pool-2", at(-20.1f, 5.0f)},
        {"pool-3", at(-12.1f, 5.1f)}, {"pool-4", at(-4.7f, 5.0f)},
        {"outside-pool", at(-27, 1.25f)},
        {"patrol", at(-15, 3.75f)}, {"gate-window", at(6.35f, 9.2f)},
        {"seam", at(9.8f, 11)}, {"garden", at(9.8f, 11.55f)},
    };
    for (const auto& point : points) {
        app.player_.spawn(point.feet, 0);
        app.world_.updateRegion(point.feet);
        auto scene = app.world_.snapshot();
        scene.lights = app.activeLights();
        const auto player = app.playerTransform();
        glFinish();
        app.renderer_.pollLightProbes(scene);
        if (!app.renderer_.captureLightProbes(scene, &player, 1))
            throw std::runtime_error("Cannot submit courtyard light sample");
        glFinish();
        const auto ready = app.renderer_.pollLightProbes(app.world_.snapshot());
        if (!ready || ready->frame != scene.frame) throw std::runtime_error("Cannot read courtyard light sample");
        const auto cpu = sampleCpuExposure(scene.lights, app.collision_, player);
        const auto gpu = ready->exposures[0];
        float error = 0;
        for (std::size_t i = 0; i < cpu.points.size(); ++i)
            error = std::max(error, std::abs(cpu.points[i] - gpu.points[i]));
        const auto count = std::count_if(scene.lights.begin(), scene.lights.begin() + maxExposureLights,
            [](const SceneLight& light) { return light.enabled; });
        const auto localLight = std::find_if(scene.lights.begin(), scene.lights.end(),
            [](const SceneLight& light) { return light.id >= 312 && light.id <= 315 && light.enabled; });
        const auto lamp = localLight == scene.lights.end() ? 0 : localLight->id;
        const auto guard = std::find_if(app.world_.definition().guards.begin(), app.world_.definition().guards.end(),
            [](const GuardRoute& route) { return route.id == 101; });
        float peak = 0;
        for (float phase = 0; phase < patrolPeriod(*guard); phase += .25f) {
            auto patrol = GuardAI(*guard);
            patrol.advancePatrol(phase);
            peak = std::max(peak, predictPatrol(app, patrol, {}, point.feet, {}, 60).peak);
        }
        out << (after ? "after" : "before") << ',' << point.name << ',' << count << ',' << lamp << ','
            << cpu.total() << ',' << gpu.total() << ',' << error << ',' << peak << '\n';
        if (error >= .06f) throw std::runtime_error("Courtyard CPU/GPU sample disagreement");
    }
}

// Follow the same actor-relative camera at the same simulation ticks in both builds.
void motionShots(Application& app, const std::filesystem::path& directory) {
    for (std::string name : {"standing","stride","crouched","guard-shadow","hidden","near"}) {
        app.session_.restart();
        InputActions reset;
        reset.resetScene = true;
        app.advance(step,reset);
        const bool guard = name=="guard-shadow";
        const Vec3 feet = at(-26.86f,name=="near" ? 6.04f : 5.55f);
        app.player_.spawn(guard ? at(-29,4) : feet,1.5708f);
        if (name=="crouched") app.player_.step({},false,true,float(step),app.collision_);
        app.world_.updateRegion(feet);
        if (guard) app.guards_.front().position_ = feet;
        auto scene = app.world_.snapshot();
        scene.lights = app.activeLights();
        auto overlay = app.sceneOverlay(scene,app.playerTransform());
        CharacterMotion motion;
        MotionInput input{feet,{},1.5708f,name=="crouched"};
        if (name=="stride") input.delta.x=.05f;
        for (int i=0;i<34;++i) motion.animate(input,float(step));
        overlay.playerPose = motion.pose();
        Shot shot{"shadow",{-24.34f,3.1f,-4.52f},{-26.88f,.28f,-4.94f},feet,1.5708f};
        auto view = camera(shot);
        view.hidePlayer = guard || name=="hidden";
        app.renderer_.drawLitScene(width,height,view,scene,app.playerTransform(),false,app.guards_,{},
            {},{},overlay);
        rawFrame(directory / (name+".bgra"));
        if (name=="hidden") {
            // Same camera, light, capsule and hidden body. Only the shadow can change.
            const auto standing = overlay.playerPose;
            input.delta.x = .05f;
            for (int i=0; i<34; ++i) motion.animate(input,float(step));
            for (bool moving : {true,false}) {
                overlay.playerPose = moving ? motion.pose() : standing;
                app.renderer_.drawLitScene(width,height,view,scene,app.playerTransform(),false,
                    app.guards_,{},{},{},overlay);
                rawFrame(directory / (moving ? "hidden-step.bgra" : "hidden-rest.bgra"));
            }
        }
    }
    for (std::string clip : {"walk","run","crouch","push","caught","guard","sneak","throw","back","press","collect","idle","panel"}) {
        app.session_.restart();
        InputActions reset;
        reset.resetScene = true;
        app.advance(step, reset);
        const bool push = clip == "push", caught = clip == "caught" || clip == "panel", guard = clip == "guard";
        app.player_.spawn(push ? at(28,52.02f) : at(-28,4.4f), push ? 0 : 1.5708f);
        const bool press = clip=="press", collect = clip=="collect";
        if (press) app.player_.spawn(at(29.5f,41.78f),-1.5708f);
        if (collect) {
            app.player_.spawn(at(23.9f,41.53f),3.14159f);
            auto cover = app.world_.transform(ObjectId::DisplayGlass);
            cover.center.y += 2.2f;
            app.world_.setTransform(ObjectId::DisplayGlass,cover);
            app.caseOpen_ = true;
        }
        app.camera_.face(1.5708f);
        app.holdPatrol_ = true;
        auto& sentry = *std::find_if(app.guards_.begin(), app.guards_.end(), [](auto& g){return g.id()==101;});
        if (caught || guard) {
            sentry.position_ = at(-29.1f,4.5f);
            sentry.yaw_ = 1.48f;
            sentry.alert_ = caught ? .999f : 0;
        }
        const bool still = caught || guard || clip=="throw" || press || collect || clip=="idle";
        const int start = still ? 0 : 25;
        const int spacing = clip=="idle" ? 14 : collect ? 9 : caught || guard ? 7 : clip == "run" ? 4 : 6;
        for (int tick=0; tick<=start+4*spacing; ++tick) {
            InputActions a;
            a.sprint = clip=="run";
            a.crouch = clip=="crouch";
            a.forward = push ? -.8f : still ? 0 : clip=="sneak" ? .35f : 1;
            a.interact = (press || collect || push) && !tick;
            a.throwDecoy = clip=="throw" && tick==0;
            if (guard) sentry.alert_ = std::min(.95f,tick*.033f);
            app.advance(step,a);
            if ((press && !app.caseOpen_) || (collect && !app.session_.carrying()))
                throw std::runtime_error("Interaction fixture failed");
            if (push && !app.grab_.held()) throw std::runtime_error("Missing push target");
            if (caught && app.session_.state()!=SessionState::Failed) throw std::runtime_error("Detection fixture failed");
            if (tick<start || (tick-start)%spacing) continue;
            const Vec3 f = guard ? sentry.position() : app.player_.position();
            const Vec3 eye = press ? Vec3{f.x+.45f,1.28f,f.z+1.62f} :
                collect ? Vec3{f.x-1.76f,1.1f,f.z+.31f} :
                clip=="idle" ? Vec3{f.x+1.86f,1.f,f.z} :
                push ? Vec3{f.x+1.54f,1.15f,f.z-.79f} :
                clip=="back" ? Vec3{f.x-1.75f,1.12f,f.z+.65f} :
                Vec3{f.x+(caught ? -.6f : guard ? 1.45f : .72f),1.12f,f.z+(guard ? 1.6f : 1.68f)};
            Shot shot{"motion",eye,{f.x,guard ? .87f : .70f,f.z},f,0};
            auto view = camera(shot);
            view.hidePlayer = guard;
            auto scene = app.world_.snapshot();
            scene.lights = app.activeLights();
            const auto player = app.playerTransform();
            app.renderer_.drawLitScene(width,height,view,scene,player,false,app.guards_,app.noises_.decoyPose(),
                app.session_.carrying() ? std::nullopt :
                    std::optional<Transform>{app.world_.transform(app.world_.definition().objective)},
                app.world_.definition().exit,app.sceneOverlay(scene,player));
            if (clip=="panel") app.drawSessionPanel(width,height);
            rawFrame(directory / (clip+std::to_string((tick-start)/spacing)+".bgra"));
        }
    }
}

void captureLook(Application& app, const std::filesystem::path& directory, const std::string& beforeLevel = {},
                 std::string_view sample = {}) {
    // v2 counterparts of the six P0 viewpoints. Both revisions use these exact poses.
    const Shot shots[] = {
        {"01-courtyard", {-29, 2.45f, -1.7f}, {-4, 2.45f, -14}, at(-26.2f, 3.35f), 1.57f},
        {"02-reception", {13.35f, 1.9f, -13.15f}, {23.7f, 1.44f, -18}, at(15.25f, 14.38f), 1.57f},
        {"03-workshop", {37.55f, 2.0f, -31.6f}, {35.0f, 1.20f, -26.2f}, at(36.35f, 29.9f), 0},
        {"04-exhibit", {25.10f, 2.22f, -45.45f}, {23.86f, 1.16f, -42.5f}, at(24.63f, 44.1f), 0},
        {"05-gallery-overhead", {21.25f, 12.8f, -29.1f}, {21, 0, -30.1f}, at(21, 30.9f), 0},
        {"06-loading", {29.7f, 2.1f, -53.02f}, {8, 1.0f, -51.55f}, at(27, 52.8f), -1.57f},
    };
    const Shot galleryShots[] = {
        {"gallery-entry", {}, {}, at(25.96f,29.25f), -1.57f},
        {"gallery-turn", {}, {}, at(25.96f,33.85f), 0},
        {"gallery-corner", {23.9f,1.6f,-24.35f}, {26.2f,1.89f,-21.45f}, at(23.9f,24.35f), 2.47f},
        {"gallery-inlay", {24.8f,1.6f,-25.43f}, {21.1f,.1f,-24.4f}, at(24.8f,25.43f), -1.8f},
        {"gallery-floor", {25.9f, 1.60f, -29.8f}, {25.0f, .12f, -31.25f}, at(25.9f, 29.8f), 0},
        {"gallery-wall", {25.52f, 1.60f, -31.8f}, {26.78f, 1.43f, -33.2f}, at(25.52f, 31.8f), 0},
        {"gallery-raking", {23.25f, 1.60f, -24.45f}, {15.0f, 1.1f, -23.50f}, at(23.25f, 24.45f), 0},
    };
    const Shot rolloutShots[] = {
        {"approach", {9.8, 1.55, -11.9}, {11.95, 1.98, -17}, at(9.8, 11.9), 0},
        {"facade", {5.75, 1.58, -17}, {12, 2.27, -17}, at(5.75, 17), 0},
        {"wing", {8.45, 1.62, -20.9}, {12, 1.98, -23.2}, at(8.45, 20.9), 0},
        {"walk", {-30.5, 1.6, -4.4}, {-15, 1.25, -4.3}, at(-30.5, 4.4), 0},
        {"pool", {-26.4, 2, -4.13}, {-24.1, 0.64, -1.4}, at(-26.4, 4.13), 0},
        {"post", {6.12, 1.6, -3.24}, {9.9, 1.3, -1.42}, at(6.12, 3.24), 0},
        {"garden", {8.74, 1.58, -13.35}, {4, 1.45, -20}, at(8.74, 13.35), 0},
        {"foyer", {13.25, 1.6, -17}, {17.8, 1.04, -16.1}, at(13.25, 17), 0},
        {"foyer-side", {15.45, 1.55, -14.38}, {20.5, 1.37, -11.6}, at(15.45, 14.38), 0},
        {"porch", {28.3, 1.58, -18}, {35.6, 1.21, -15.2}, at(28.3, 18), 0},
        {"studio", {33.2, 1.6, -22.75}, {31.2, 1.02, -26.9}, at(33.2, 22.75), 0},
        {"workbench", {36.1, 1.52, -29.3}, {38.6, 1, -27.32}, at(36.1, 29.3), 0},
        {"control", {30.07, 1.58, -40.34}, {27, 1.27, -42.7}, at(30.07, 40.34), 0},
        {"case", {25.1, 1.62, -45.4}, {23.86, 1.04, -42.5}, at(25.1, 45.4), 0},
        {"exhibit", {17.6, 1.55, -39.48}, {13.5, 1.6, -44.1}, at(17.6, 39.48), 0},
        {"freight", {29.7, 1.58, -53}, {8, 1.2, -52.63}, at(29.7, 53), 0},
        {"w8", {9.9,1.55,-7.34}, {8,1.42,-9.62}, at(9.9,7.34),0},
        {"garden-path", {9.8,1.55,-11.64}, {10.33,.42,-14.6}, at(9.8,11.64),0},
        {"apron", {25.8,1.55,-46.97}, {29,.35,-48.65}, at(25.8,46.97),0},
        {"return", {2,1.6,-21.5}, {12,2.47,-24}, at(2,21.5),0},
        {"rack", {21.8, 1.59, -49.78}, {16, 1.03, -47.8}, at(21.8, 49.78), 0},
    };
    const Shot portalShots[] = {
        {"approach", {9.8f,1.55f,-11.9f}, {11.95f,1.98f,-17}, at(9.8f,11.9f), .4f},
        {"portal", {5.75f,1.58f,-17}, {12,2.27f,-17}, at(5.75f,17), 1.57f},
        {"inside", {16.2f,1.55f,-16.5f}, {12,1.46f,-17}, at(16.2f,16.5f), -1.57f},
        {"threshold", {9.1f,1.5f,-18.1f}, {12,1.52f,-17}, at(9.1f,18.1f), 1.9f},
    };
    const Shot lawnShots[] = {
        {"lawn-entry", {-30.5f, 1.60f, -4.4f}, {-10, 1.05f, -4.4f}, at(-30.5f, 4.4f), 1.57f},
        {"lawn-edge", {-27.7f, 1.60f, -4.85f}, {-25.5f, .24f, -6.0f}, at(-27.7f, 4.85f), 1.57f},
        {"lawn-garden", {7.3f, 1.60f, -18.6f}, {11.7f, .75f, -17.1f}, at(7.3f, 18.6f), 1.57f},
    };
    const Shot lanternShots[] = {
        {"lantern-pool-1", {-29.5f, 2.1f, -3.8f}, {-27.0f, .02f, -4.95f}, at(-29.5f, 3.8f), 1.57f},
        {"lantern-pool-2", {-22.6f, 2.1f, -3.8f}, {-20.1f, .02f, -5.0f}, at(-22.6f, 3.8f), 1.57f},
        {"lantern-pool-3", {-14.6f, 2.1f, -3.8f}, {-12.1f, .02f, -5.1f}, at(-14.6f, 3.8f), 1.57f},
        {"lantern-pool-4", {-7.2f, 2.1f, -3.8f}, {-4.7f, .02f, -5.0f}, at(-7.2f, 3.8f), 1.57f},
        {"lantern-seam", {10.85f, 1.60f, -10.9f}, {10.85f, 1.38f, -16.8f}, at(10.85f, 10.9f), 0},
        {"lantern-window", {5.0f, 1.56f, -3.55f}, {9.8f, 1.45f, -11.45f}, at(5.0f, 3.55f), 0},
    };
    const Shot fountainShots[] = {
        {"fountain-entry", {-30.5f, 1.60f, -4.4f}, {-17, .94f, -3.1f}, at(-30.5f, 4.4f), 1.57f},
        {"fountain-close", {-25.95f, 1.68f, -3.48f}, {-24.10f, .84f, -1.40f}, at(-25.95f, 3.48f), 1.57f},
    };
    const auto draw = [&](const Shot& shot, const std::string& name, bool hidePlayer, bool hideGuards, float wind = 0) {
        const bool entry = sample == "gallery" && (std::string_view(shot.name) == "gallery-entry" ||
            std::string_view(shot.name) == "gallery-turn");
        if (entry) app.camera_.face(shot.yaw);
        auto view = entry ? app.currentView(app.playerTransform()) : camera(shot);
        view.hidePlayer = hidePlayer && !entry;
        auto scene = app.world_.snapshot();
        scene.lights = app.activeLights();
        const auto player = app.playerTransform();
        auto overlay = app.sceneOverlay(scene, player);
        overlay.waterTime += wind;
        const std::vector<GuardAI> empty;
        app.renderer_.drawLitScene(width, height, view, scene, player, false, hideGuards ? empty : app.guards_, {},
            app.world_.transform(app.world_.definition().objective), app.world_.definition().exit, overlay);
        if (!name.empty()) rawFrame(directory / (name + ".bgra"));
    };
    if (sample == "interior") {
        app.session_.restart();
        const Shot views[] = {
            {"court",{-19.6,1.57,-3.6},{-19.6,1.91,-0},at(-19.6,3.6),0},
            {"garden",{6.1,1.57,-21.5},{6,1.91,-25},at(6.1,21.5),0},
            {"porch_sign",{35.45,1.57,-13.65},{39,1.91,-13.4},at(35.45,13.65),0},
            {"foyer_sign",{22.97,1.57,-17.5},{22.55,1.91,-20.85},at(22.97,17.5),0},
            {"foyer_art",{22.95,1.57,-14.1},{26.85,1.91,-14},at(22.95,14.1),0},
            {"tools",{35.6,1.57,-29.3},{39,1.91,-29.6},at(35.6,29.3),0},
            {"studio_sign",{29.82,1.57,-28.3},{27.15,1.91,-27.04},at(29.82,28.3),0},
            {"study",{36.5,1.57,-30},{36.8,1.91,-34},at(36.5,30),0},
            {"west_art",{14.93,1.57,-24.7},{12,1.91,-24.8},at(14.93,24.7),0},
            {"west_window",{16.7,1.57,-32},{12,1.91,-32},at(16.7,32),0},
            {"hall_sign",{17.45,1.57,-36.6},{15.1,1.91,-37.85},at(17.45,36.6),0},
            {"hall_art",{16.9,1.57,-42.17},{12,1.91,-43.3},at(16.9,42.17),0},
            {"dock_sign",{23,1.57,-43.98},{21.1,1.91,-45.85},at(23,43.98),0},
            {"exit_sign",{5,1.57,-51.05},{4.55,1.91,-54},at(5,51.05),0},
            {"dock_art",{24,1.57,-51.25},{24.86,1.71,-54},at(24,51.25),0},
            {"sconce",{14.45f,1.47f,-16.1f},{12.35f,1.41f,-13.75f},at(14.45f,16.1f),0},
            {"aisle",{16.45f,1.5f,-27.6f},{12.1f,1.27f,-27.7f},at(16.45f,27.6f),0},
            {"north",{16.9f,1.59f,-33.7f},{13.35f,1.18f,-35.2f},at(16.9f,33.7f),0},
            {"brass",{16.25f,1.5f,-43.2f},{12.06f,1.07f,-43.2f},at(16.25f,43.2f),0},
            {"south",{15.7f,1.57f,-17.4f},{16.5f,1.26f,-11},at(15.7f,17.4f),0},
            {"column",{19.1f,1.55f,-14.72f},{15.2f,.82f,-13.2f},at(19.1f,14.72f),0},
            {"west",{17.8f,1.55f,-34.6f},{12,1.46f,-32.3f},at(17.8f,34.6f),0},
            {"desk",{15.3f,1.56f,-16.3f},{20,1.42f,-20.8f},at(15.3f,16.3f),0},
            {"east",{24.9f,1.58f,-17.4f},{23.4f,1.35f,-11.4f},at(24.9f,17.4f),0},
        };
        const auto captureInterior = [&](const Shot& shot) {
            app.player_.spawn(shot.feet,shot.yaw);
            app.world_.updateRegion(shot.feet);
            draw(shot,shot.name,true,false);
            if (std::string_view(shot.name) == "sconce") {
                InputActions compare;
                compare.toggleWallLamp = true;
                app.advance(step, compare);
                if (!app.comparingWallLamps_) throw std::runtime_error("K did not freeze");
                draw(shot, "sconce-off", true, false);
                app.advance(step, compare);
                draw(shot, "sconce-restored", true, false);
            }
        };
        for (const auto& shot : views) captureInterior(shot);
        for (const auto& shot : rolloutShots) {
            const std::string_view n = shot.name;
            if (n=="walk" || n=="foyer" || n=="porch" || n=="studio" || n=="case" || n=="freight")
                captureInterior(shot);
        }
        return;
    }
    if (sample == "reflection") {
        std::ofstream timings(directory / "reflection.csv");
        if (!timings) throw std::runtime_error("Cannot write reflection timings");
        timings << "view,off,on\n";
        GLuint stamps[2];
        glGenQueries(2, stamps);
        const auto measure = [&](const Shot& shot) {
            app.player_.spawn(shot.feet, shot.yaw);
            app.world_.updateRegion(shot.feet);
            for (bool enabled : {false, true}) {
                app.renderer_.setGalleryComparison(true, enabled);
                draw(shot, std::string(enabled ? "after_" : "before_") + shot.name, true, false);
            }
            // Timestamp pairs can enclose the renderer's individual TIME_ELAPSED passes.
            for (int i = -6; i < 30; ++i) {
                double ms[2]{};
                for (int pass = 0; pass < 2; ++pass) {
                    const int enabled = pass ^ (i & 1);
                    app.renderer_.setGalleryComparison(true, enabled != 0);
                    glQueryCounter(stamps[0], GL_TIMESTAMP);
                    draw(shot, {}, true, false);
                    glQueryCounter(stamps[1], GL_TIMESTAMP);
                    GLuint64 start, end;
                    glGetQueryObjectui64v(stamps[1], GL_QUERY_RESULT, &end);
                    glGetQueryObjectui64v(stamps[0], GL_QUERY_RESULT, &start);
                    ms[enabled] = double(end - start) / 1e6;
                }
                if (i >= 0) timings << shot.name << ',' << ms[0] << ',' << ms[1] << '\n';
            }
        };
        for (const auto& shot : rolloutShots) {
            const std::string_view n = shot.name;
            if (n == "walk" || n == "foyer" || n == "studio" || n == "case" || n == "control" ||
                n == "freight" || n == "porch" || n == "w8") measure(shot);
        }
        measure({"floor", {25.1f,.49f,-45.4f}, {23.86f,.36f,-42.5f}, at(25.1f,45.4f),0});
        measure({"door", {12,1.25f,-17}, {18,.46f,-17}, at(12,17),0});
        glDeleteQueries(2, stamps);
        return;
    }
    if (sample == "ao") {
        std::ofstream timings(directory / "ao.csv");
        if (!timings) throw std::runtime_error("Cannot write AO timings");
        timings << "view,sample,ms\n";
        const auto measure = [&](const Shot& shot) {
            app.player_.spawn(shot.feet,shot.yaw);
            app.world_.updateRegion(shot.feet);
            auto effects = app.postEffects_;
            if (!effects.ambientOcclusion) throw std::runtime_error("v2 SSAO must start enabled");
            effects.ambientOcclusion = false;
            app.renderer_.setPostEffects(effects);
            draw(shot, std::string("before_")+shot.name,true,false);
            effects.ambientOcclusion = true;
            app.renderer_.setPostEffects(effects);
            draw(shot, std::string("after_")+shot.name,true,false);
            // Only the offline audit waits for each timestamp. Normal play polls asynchronously.
            for (int i=-5; i<30; ++i) {
                draw(shot, {},true,false);
                glFinish();
                const auto ms = app.renderer_.occlusionGpuMilliseconds();
                if (!ms || *ms<=0) throw std::runtime_error("Missing SSAO timer");
                if (i>=0) timings << shot.name << ',' << i << ',' << *ms << '\n';
            }
        };
        for (const auto& shot : rolloutShots) {
            const std::string_view n = shot.name;
            if (n=="walk" || n=="foyer-side" || n=="studio" || n=="case" || n=="freight" || n=="control")
                measure(shot);
        }
        measure({"corner", {13.82f,1.24f,-23.35f},{12.12f,.47f,-21.24f},at(13.82f,23.35f),0});
        measure({"bench", {18.1f,.84f,-13.44f},{19.5f,.43f,-11.53f},at(18.1f,13.44f),0});
        return;
    }
    if (sample == "wood") {
        // Track the broad face from the north. Non-periodic offsets reveal world-locked grain.
        const auto id = static_cast<ObjectId>(54);
        auto cover = app.world_.transform(id);
        for (const float x : {28.f, 27.36f, 26.73f}) {
            cover.center.x = x;
            app.world_.setTransform(id,cover);
            const Shot shot{"wood", {x,.95f,-53.53f}, {x,.95f,-51.15f}, at(x,52.55f), 0};
            app.player_.spawn(shot.feet,shot.yaw);
            app.world_.updateRegion(shot.feet);
            draw(shot,"wood-"+std::to_string(std::lround((28.f-x)*100)),true,true);
        }
        return;
    }
    const bool compareFinish = beforeLevel == "M30b";
    const auto revised = app.world_.definition();
    const auto capture = [&](const Shot& shot, bool after) {
        app.player_.spawn(shot.feet, shot.yaw);
        app.world_.updateRegion(shot.feet);
        const auto name = std::string(after ? "after_" : "before_") + shot.name;
        app.renderer_.setNightLook(after || !beforeLevel.empty());
        app.renderer_.setVolumetricLighting(true);
        draw(shot, name, !sample.empty(), false);
        if (!sample.empty()) return;
        draw(shot, name + "-no-player", true, false);
        draw(shot, name + "-no-guards", false, true);
        app.renderer_.setVolumetricLighting(false);
        draw(shot, name + "-no-volume", false, false);
    };
    std::ofstream lanternMeasurements;
    if (sample == "lantern") {
        lanternMeasurements.open(directory / "courtyard-light.csv");
        if (!lanternMeasurements) throw std::runtime_error("Cannot write courtyard measurements");
        lanternMeasurements << "revision,point,exposure_slots,lamp_id,cpu,gpu,max_point_error,g101_peak\n";
    }
    for (bool after : {false, true}) {
        if (!beforeLevel.empty()) {
            app.renderer_.setSurfaceDetail(!compareFinish || after);
            app.world_.reload(after || compareFinish ? revised : loadLevel(std::filesystem::u8path(beforeLevel),"museum-v2-play"));
            app.resetPlayer();
        }
        if (sample == "gallery") {
            for (const auto& shot : galleryShots) capture(shot, after);
        } else if (sample == "rollout") {
            for (const auto& shot : rolloutShots) capture(shot, after);
        } else if (sample == "portal") {
            for (const auto& shot : portalShots) capture(shot, after);
        } else if (sample == "lawn") {
            for (const auto& shot : lawnShots) capture(shot, after);
            if (after && compareFinish) {
                // No water in this crop. Only the tuft vertices depend on the clock.
                for (int frame=0; frame<3; ++frame)
                    draw(lawnShots[1], "wind-"+std::to_string(frame), true, true, frame ? 1.25f : 0.f);
            }
        } else if (sample == "lantern") {
            for (const auto& shot : lanternShots) capture(shot, after);
            measureCourtyardLantern(app, lanternMeasurements, after);
        } else if (sample == "fountain") {
            for (const auto& shot : fountainShots) capture(shot, after);
        } else {
            for (const auto& shot : shots) capture(shot, after);
        }
    }
    if (sample != "fountain") return;
    const Capsule route{at(-29.5f, 3.35f), .28f, 1.7f};
    const auto clear = app.collision_.moveCapsule(route, {10, 0, 0});
    if (std::abs(clear.x - route.feet.x - 10) > .005f ||
        !app.collision_.overlaps({at(-24.1f, 1.4f), .28f, 1.7f}))
        throw std::runtime_error("The moved fountain must block its basin and leave the stone route clear");

    app.session_.restart();
    const auto& close = fountainShots[1];
    for (int i = 0; i < 17; ++i) app.advance(step, {});
    draw(close, "fountain-motion-a", true, false);
    InputActions pause;
    pause.pause = true;
    app.advance(step, pause);
    const auto pausedTime = app.session_.elapsed();
    draw(close, "fountain-paused-a", true, false);
    for (int i = 0; i < 23; ++i) app.advance(step, {});
    if (app.session_.elapsed() != pausedTime || app.session_.state() != SessionState::Paused)
        throw std::runtime_error("Fountain animation clock advanced while paused");
    draw(close, "fountain-paused-b", true, false);
    app.advance(step, pause);
    for (int i = 0; i < 19; ++i) app.advance(step, {});
    if (app.session_.elapsed() <= pausedTime || !app.session_.playing())
        throw std::runtime_error("Fountain animation did not resume");
    draw(close, "fountain-motion-b", true, false);
    constexpr float fountainX = -24.1f, fountainZ = -1.4f, ringViewRadius = 1.31f;
    for (int i = 0; i < 8; ++i) {
        const float angle = i * .7853981634f;
        const Shot side{"", {fountainX + ringViewRadius * std::cos(angle), 1.53f,
            fountainZ + ringViewRadius * std::sin(angle)}, {fountainX, .82f, fountainZ}, close.feet, 0};
        draw(side, "fountain-side-" + std::to_string(i + 1), true, false);
    }

    // Test below the translucent surface at radii clear of the column and upper tiers.
    const struct { float radius, floorY, waterY; } basins[]{
        {.67f, .354f, .441f}, {.365f, .794f, .884f}, {.226f, 1.189f, 1.260f},
    };
    std::vector<float> depth(width * height);
    const auto centerDepth = [&](CameraView view) {
        constexpr float nearPlane = .10f, farPlane = 100.0f;
        view.hidePlayer = true;
        auto scene = app.world_.snapshot();
        scene.lights = app.activeLights();
        const auto player = app.playerTransform();
        app.renderer_.drawLitScene(width, height, view, scene, player, false, {}, {}, {}, {},
            app.sceneOverlay(scene, player));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, app.renderer_.postProcess_.sceneDepth());
        glGetTexImage(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, GL_FLOAT, depth.data());
        const float z = depth[(height / 2) * width + width / 2];
        return nearPlane * farPlane / (farPlane - z * (farPlane - nearPlane));
    };
    for (const auto& basin : basins) {
        constexpr float eyeY = 3.0f;
        float lowestHit = eyeY;
        for (const Vec3 direction : {Vec3{1,0,0}, Vec3{-1,0,0}, Vec3{0,0,1}, Vec3{0,0,-1}}) {
            const Vec3 target{fountainX + direction.x * basin.radius, 0, fountainZ + direction.z * basin.radius};
            const float hitY = eyeY - centerDepth(camera({"", {target.x, eyeY, target.z}, target, close.feet, 0}));
            lowestHit = std::min(lowestHit, hitY);
        }
        if (lowestHit < basin.floorY - .012f || lowestHit > basin.waterY - .004f)
            throw std::runtime_error("Fountain depth did not stop below the water at the stone basin: y=" +
                std::to_string(lowestHit));
        std::cout << "Fountain stone below water: radius=" << basin.radius << " lowest y=" << lowestHit << '\n';
    }
    const struct { float height, radius; } walls[]{{.393f, 1.031f}, {.827f, .598f}, {1.214f, .330f}};
    for (const auto& wall : walls) {
        for (int i = 0; i < 16; ++i) {
            const float angle = .3926990817f * i;
            const Vec3 eye{fountainX + ringViewRadius * std::cos(angle), wall.height,
                fountainZ + ringViewRadius * std::sin(angle)};
            const float radius = ringViewRadius -
                centerDepth(camera({"", eye, {fountainX, wall.height, fountainZ}, close.feet, 0}));
            if (radius < wall.radius * .976f - .006f || radius > wall.radius + .012f)
                throw std::runtime_error("Fountain wall depth at angle " + std::to_string(i) +
                    " and height " + std::to_string(wall.height) + ": hit radius " + std::to_string(radius));
        }
    }
    std::cout << "Fountain walls: 48 perimeter depth samples passed\n";
}

void benchmark(Application& app, const std::filesystem::path& directory) {
    useProgram = __glewUseProgram;
    __glewUseProgram = recordProgram;
    drawInstances = __glewDrawArraysInstanced;
    __glewDrawArraysInstanced = recordInstances;
    sceneProgram = app.renderer_.shader_.handle_;
    for (int run = 1; run <= 3; ++run) {
        std::ofstream trace(directory / ("v2-play-perf-" + std::to_string(run) + ".csv"));
        if (!trace) throw std::runtime_error("Cannot write benchmark trace");
        traceHeader(trace);
        Walkthrough replay{app, Candidate{}, &trace, true};
        replay.begin();
        for (int i = 0; i < 90; ++i) app.drawFrame(width, height);
        glFinish();
        try { replay.run(); }
        catch (const Detection&) {
            throw std::runtime_error(std::string("Benchmark was detected, trace recorded in ") + replay.section +
                " by " + std::to_string(app.session_.detectedBy()->id));
        }
        std::cout << "Run " << run << " escaped in " << replay.ticks * step << " s, foot=" << replay.footDistance << '\n';
    }
}

void captureObservation(Application& app, const std::filesystem::path& directory, const std::string& beforeFile) {
    const auto revised = app.world_.definition();
    const auto place = [&](Vec3 feet) { app.player_.spawn(feet, 0); app.world_.updateRegion(feet); };
    const auto render = [&](const CameraView& view, const char* name) {
        auto scene = app.world_.snapshot();
        scene.lights = app.activeLights();
        const auto player = app.playerTransform();
        app.renderer_.drawLitScene(width, height, view, scene, player, false, app.guards_,
            app.noises_.decoyPose(), app.session_.carrying() ? std::optional<Transform>{} :
                std::optional<Transform>{app.world_.transform(app.world_.definition().objective)},
            app.world_.definition().exit, app.sceneOverlay(scene, player));
        rawFrame(directory / (std::string(name) + ".bgra"));
    };
    const auto resetFor = [&](const LevelDefinition& level) {
        app.world_.reload(level);
        app.resetPlayer();
        app.session_.restart();
        app.noises_ = {};
    };
    constexpr Vec3 consoleFeet = {29.8f, 0, -42.5f};
    place(consoleFeet);
    app.camera_.face(-1.5707963f);
    auto consoleView = app.currentView(app.playerTransform());
    consoleView.hidePlayer = true;
    constexpr Vec3 throwFeet = {5, 0, -3.55f};
    auto gateView = camera({"bell", {5, 1.56f, -3.55f}, {9.8f, 1.35f, -11.45f}, throwFeet, 0});
    gateView.hidePlayer = true;

    resetFor(loadLevel(std::filesystem::u8path(beforeFile), "museum-v2-play"));
    place(throwFeet);
    render(gateView, "before_bell_window");
    place(at(30, 33.4f)); // Use the old workshop's slots from the same exterior eye.
    render(consoleView, "before_console_window");

    resetFor(revised);
    place(throwFeet);
    render(gateView, "after_bell_window");
    app.camera_.face(std::atan2(-1.65f, 3.85f));
    InputActions toss;
    toss.throwDecoy = true;
    app.advance(step, toss);
    for (int i = 0; i < 58; ++i) app.advance(step, {});
    if (!app.guards_[3].investigatingDecoy()) throw std::runtime_error("Bell capture missed the guard response");
    render(gateView, "detail_bell_turn");

    resetFor(revised);
    place(consoleFeet);
    app.camera_.face(-1.5707963f);
    render(consoleView, "after_console_window");
    InputActions use;
    use.interact = true;
    app.advance(step, use);
    for (int i = 0; i < 36; ++i) app.advance(step, {});
    if (!app.caseOpen_ || app.caseLiftProgress_ >= 1) throw std::runtime_error("Console capture missed the lift");
    render(consoleView, "detail_console_lifting");
    for (int i = 0; i < 38; ++i) app.advance(step, {});
    if (app.caseLiftProgress_ != 1) throw std::runtime_error("Console capture ended before the lift");
    render(consoleView, "detail_console_raised");

    // Orbit the open case at eye height, then exercise pickup and restart.
    const auto display = [&](Vec3 eye, const char* name) {
        const Vec3 feet{eye.x, 0, eye.z};
        place(feet);
        auto view = camera({name, eye, {23.9f, .86f, -42.5f}, feet, 0});
        view.hidePlayer = true;
        render(view, name);
    };
    display({21.45f,1.36f,-42.5f}, "case_west");
    display({25.55f,1.52f,-42.5f}, "case_east");
    display({22.7f,1.52f,-41.3f}, "case_corner");
    const Vec3 front{23.9f,1.52f,-41.2f};
    display(front, "case_open");
    app.advance(step, use);
    if (!app.session_.carrying()) throw std::runtime_error("Open case pickup failed");
    display(front, "case_empty");
    InputActions restart;
    restart.resetScene = true;
    app.advance(step, restart);
    if (app.caseOpen_ || app.session_.carrying()) throw std::runtime_error("Case did not reset");
    display(front, "case_closed");
}
}

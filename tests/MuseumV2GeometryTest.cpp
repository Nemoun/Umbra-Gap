#include "../src/app/ThirdPersonCamera.hpp"
#include "../src/physics/CollisionWorld.hpp"
#include "../src/scene/LevelLoader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <stdexcept>

namespace {
using namespace umbra;
constexpr float radius = .35f;
constexpr float standing = 1.40f;
constexpr float crouching = .80f;
constexpr float pi = 3.14159265f;

constexpr Vec3 point(float x, float north, float y = 0) { return {x, y, -north}; }
Vec3 subtract(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float distance(Vec3 a, Vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }
void require(bool pass, const std::string& message) {
    if (!pass) throw std::runtime_error(message);
}
bool walk(const CollisionWorld& world, Vec3 from, Vec3 to, float height = standing) {
    const Capsule capsule{from, radius, height};
    return !world.overlaps(capsule) && !world.overlaps({to, radius, height}) &&
           distance(world.moveCapsule(capsule, subtract(to, from)), to) < .00025f;
}

struct Door {
    Vec3 center;
    bool acrossX;
    float width;
    Vec3 offset(float normal, float tangent) const {
        return {center.x + (acrossX ? normal : tangent), 0, center.z - (acrossX ? tangent : normal)};
    }
};
// Acceptance coordinates copied from P1.1, independently of the generator.
constexpr std::array<Door, 9> doors{{
    {point(-32, 4.4f), true, 2.8f}, {point(9.8f, 11), false, 2.8f},
    {point(12, 17), true, 3.2f}, {point(27, 18), true, 2.6f},
    {point(35.5f, 21), false, 2.6f}, {point(27, 29.2f), true, 2.6f},
    {point(17.8f, 38), false, 2.6f}, {point(24.5f, 46), false, 2.8f},
    {point(0, 52.55f), true, 2.6f},
}};

void checkDoors(const CollisionWorld& world) {
    for (std::size_t i = 0; i < doors.size(); ++i) {
        const Door& door = doors[i];
        const auto open = [&](float offset) {
            return walk(world, door.offset(-.56f, offset), door.offset(.56f, offset)) &&
                   walk(world, door.offset(.56f, offset), door.offset(-.56f, offset));
        };
        require(open(0), "D" + std::to_string(i) + " is blocked at the center");
        const auto edge = [&](float side) {
            float inside = 0;
            float outside = door.width / 2 + .30f;
            for (int step = 0; step < 16; ++step) {
                const float next = (inside + outside) / 2;
                (open(side * next) ? inside : outside) = next;
            }
            return inside;
        };
        const float band = edge(-1) + edge(1);
        require(std::abs(band + 2 * radius - door.width) < .01f && band >= 1.7f,
                "D" + std::to_string(i) + " measured wrong clear width: " + std::to_string(band + 2 * radius));
        std::cout << 'D' << i << ' ' << band + 2 * radius << ' ' << band << '\n';
    }
    for (const auto index : {3u, 4u, 5u}) {
        // The workshop exit's usable line stays 45 cm north of the door center.
        const float offset = index == 5 ? .45f : 0;
        require(walk(world, doors[index].offset(-1.8f, offset), doors[index].offset(1.8f, offset)),
                "Employee approach loses its 1.8 m clear line at D" + std::to_string(index));
    }
}

struct Room {
    const char* name;
    float x0, x1, n0, n1, height;
    Vec3 sample;
    bool outdoor;
};

void checkRooms(const LevelDefinition& level, const CollisionWorld& world) {
    const Room rooms[] = {
        {"A-west", -32, 0, 0, 7, 2.8f, point(-25, 3.5f), true},
        {"A-east", 0, 12, 0, 11, 2.8f, point(4, 2), true},
        {"B", 0, 12, 11, 25, 2.8f, point(10, 20), true},
        {"C", 12, 27, 11, 21, 3.48f, point(14, 14)},
        {"D", 27, 39, 11, 21, 3.2f, point(32, 14)},
        {"F", 27, 39, 21, 34, 3.6f, point(36, 25)},
        {"G", 12, 27, 21, 38, 4.25f, point(20, 30)},
        {"H", 12, 27, 38, 46, 4.25f, point(18, 42)},
        {"I", 0, 32, 46, 54, 3.65f, point(20, 52.5f)},
    };
    for (const auto& [name, x0, x1, n0, n1, height, sample, outdoor] : rooms) {
        const auto floor = world.castSegment({sample.x, .05f, sample.z}, {sample.x, -.5f, sample.z}, CollisionMask::Solid);
        require(floor.has_value(), std::string(name) + " missing floor");
        const auto body = std::find_if(level.boxes.begin(), level.boxes.end(), [&](const SceneBox& box) { return box.id == floor->object; });
        const auto& [center, halfSize, yaw] = body->transform;
        require(std::abs(center.x - halfSize.x - x0) < .01f && std::abs(center.x + halfSize.x - x1) < .01f &&
                std::abs(-center.z - halfSize.z - n0) < .01f && std::abs(-center.z + halfSize.z - n1) < .01f,
                std::string(name) + " floor dimensions differ from P1.1");
        if (outdoor) {
            const Vec3 from = point(name[2] == 'w' ? -25.f : 4.f, n1 - .3f, height - .025f);
            const Vec3 to{from.x, from.y, from.z - .8f};
            require(world.castSegment(from, to, CollisionMask::Solid) &&
                    !world.castSegment({from.x, height + .025f, from.z}, {to.x, height + .025f, to.z}, CollisionMask::Solid),
                    std::string(name) + " perimeter height differs from P1.1");
        } else {
            const auto hit = world.castSegment({sample.x, .05f, sample.z}, {sample.x, 5, sample.z}, CollisionMask::Solid);
            require(hit && std::abs(.05f + 4.95f * hit->fraction - height) < .01f,
                    std::string(name) + " ceiling height differs from P1.1");
        }
        std::cout << name << ' ' << 2 * halfSize.x << ' ' << 2 * halfSize.z << ' ' << height << '\n';
    }
}

struct Path {
    float length = 0;
    std::vector<Vec3> points;
};

class WalkGrid {
public:
    explicit WalkGrid(const SceneBoxes& boxes, float height = standing)
        : blocked_(columns * rows, false), height_(height) {
        for (const auto& box : boxes) add(box);
    }

    void add(const SceneBox& box) {
        if (!matchesMask(box.collision, CollisionMask::Solid)) return;
        require(box.transform.yaw == 0, "Walk grid broad phase expects axis-aligned graybox geometry");
        const auto& [center, half, yaw] = box.transform;
        const int x0 = std::max(0, cell(center.x - half.x - radius, originX) - 1);
        const int x1 = std::min(columns - 1, cell(center.x + half.x + radius, originX) + 1);
        const int n0 = std::max(0, cell(-center.z - half.z - radius, originN) - 1);
        const int n1 = std::min(rows - 1, cell(-center.z + half.z + radius, originN) + 1);
        const SceneBoxes single{box};
        const CollisionWorld local(single);
        for (int n = n0; n <= n1; ++n) {
            for (int x = x0; x <= x1; ++x) {
                const int id = n * columns + x;
                // The shortest route uses standing height; sealed cuts are also
                // tested on a crouching grid to catch low escape openings.
                if (local.overlaps({position(id), radius, height_})) blocked_[id] = true;
            }
        }
    }

    std::vector<Vec3> search(Vec3 start, Vec3 end) const {
        const int from = cell(-start.z, originN) * columns + cell(start.x, originX);
        const int to = cell(-end.z, originN) * columns + cell(end.x, originX);
        require(!blocked_[from] && !blocked_[to], "Blocked grid search endpoint");
        std::vector<float> cost(blocked_.size(), std::numeric_limits<float>::infinity());
        std::vector<int> parent(blocked_.size(), -1);
        using Entry = std::pair<float, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
        cost[from] = 0;
        queue.emplace(distance(start, end), from);
        while (!queue.empty()) {
            const auto [score, current] = queue.top();
            queue.pop();
            if (current == to) {
                std::vector<Vec3> route{end};
                for (int p = to; p != from; p = parent[p]) route.push_back(position(p));
                route.push_back(position(from));
                route.push_back(start);
                std::reverse(route.begin(), route.end());
                return route;
            }
            if (score > cost[current] + distance(position(current), position(to)) + .0001f) continue;
            const int x = current % columns;
            const int n = current / columns;
            for (int dn = -1; dn <= 1; ++dn) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if ((!dx && !dn) || x + dx < 0 || x + dx >= columns || n + dn < 0 || n + dn >= rows) continue;
                    const int next = current + dn * columns + dx;
                    if (blocked_[next] || blocked_[current + dx] || blocked_[current + dn * columns]) continue;
                    const float candidate = cost[current] + (dx && dn ? 1.41421356f : 1.f) * spacing;
                    if (candidate >= cost[next]) continue;
                    cost[next] = candidate;
                    parent[next] = current;
                    queue.emplace(candidate + distance(position(next), position(to)), next);
                }
            }
        }
        return {};
    }

private:
    static constexpr float spacing = .1f;
    static constexpr float originX = -35;
    static constexpr float originN = -1;
    static constexpr int columns = 761;
    static constexpr int rows = 561;
    static int cell(float value, float origin) { return static_cast<int>(std::lround((value - origin) / spacing)); }
    static Vec3 position(int id) { return point(originX + id % columns * spacing, originN + id / columns * spacing); }
    std::vector<bool> blocked_;
    float height_ = standing;
};

Path measure(const WalkGrid& grid, const CollisionWorld& world, Vec3 start, Vec3 end) {
    if (walk(world, start, end)) return {distance(start, end), {start, end}};
    const auto route = grid.search(start, end);
    require(!route.empty(), "No path between measurement points");
    Path path{0, {start}};
    for (std::size_t i = 0; i + 1 < route.size();) {
        std::size_t next = route.size() - 1;
        while (next > i && !walk(world, route[i], route[next])) --next;
        require(next > i, "Grid path contains a blocked sweep");
        path.length += distance(route[i], route[next]);
        path.points.push_back(route[next]);
        i = next;
    }
    return path;
}

void checkSeals(const LevelDefinition& level) {
    const WalkGrid crouchGrid(level.boxes, crouching);
    const Vec3 end = level.exit.center;
    const Vec3 finish{end.x, 0, end.z};
    require(!crouchGrid.search(level.playerSpawn.position, finish).empty(), "Unsealed graybox is disconnected");
    const std::array<SceneBox, 4> seals{{
        {static_cast<ObjectId>(9001), {point(9.8f, 5.9f, 1.4f), {1.41f, 1.4f, .1f}}, 1},
        {static_cast<ObjectId>(9002), {point(35.5f, 18.45f, 1.6f), {1.31f, 1.6f, .1f}}, 1},
        {static_cast<ObjectId>(9003), {point(21, 33, 2.125f), {1.31f, 2.125f, .1f}}, 1},
        {static_cast<ObjectId>(9004), {point(16, 52.35f, 1.825f), {.1f, 1.825f, 1.77f}}, 1},
    }};
    for (std::size_t i = 0; i < seals.size(); ++i) {
        auto closed = crouchGrid;
        closed.add(seals[i]);
        require(closed.search(level.playerSpawn.position, finish).empty(),
                "A route bypasses sealed checkpoint " + std::to_string(i + 1));
    }
    std::cout << "All four sealed checkpoints disconnect the exit\n";
}

void checkPaths(const LevelDefinition& level, const CollisionWorld& world, const char* replayPath) {
    checkSeals(level);
    const WalkGrid grid(level.boxes);
    const Vec3 end = level.exit.center;
    const Vec3 finish{end.x, 0, end.z};

    // Published centerline waypoints from P1.1, including the lamp detour and
    // transport axis. They are a reference ruler, not navigation input.
    const std::vector<Vec3> reference[] = {
        {point(-30.5f, 4.4f), point(-16, 4.4f), point(-9, 4.1f), point(-2, 3.65f), point(5, 3.55f),
         point(7.65f, .65f), point(8.8f, .65f), point(9.8f, 1.25f)},
        {}, {point(16, 17), point(16, 13.5f), point(23, 13.5f), point(23, 18)},
        {point(30, 18), point(30, 15.5f), point(34.8f, 15.5f), point(35.5f, 15.5f)},
        {point(35.5f, 22.5f), point(37, 23.5f), point(37, 31.5f), point(34.5f, 31.5f), point(34.5f, 29.2f)},
        {point(25.2f, 29.2f), point(25.2f, 24), point(21, 24), point(21, 25.65f), point(23.15f, 25.65f),
         point(25.55f, 25.65f), point(21, 25.65f), point(21, 27.1f), point(21, 36.45f), point(17.8f, 36.45f)},
        {point(17.8f, 41.8f), point(22.8f, 41.8f), point(24.5f, 41.8f)},
        {point(28, 48.2f), point(28, 52), point(4, 52), point(2, 52), point(2, 53), point(.4f, 53)},
    };
    std::ofstream replay;
    if (replayPath) {
        replay.open(replayPath);
        require(static_cast<bool>(replay), "Cannot write graybox replay route");
        replay << std::fixed << std::setprecision(4);
    }
    // Rehearse landmark approaches, the safe side of each obstruction and
    // both knees of the loading lane instead of timing grid zigzags.
    const std::vector<Vec3> via[] = {
        {point(5, 3.55f), point(8.75f, .6f), point(9.8f, 1.4f)}, {},
        {point(16, 13.5f), point(23, 13.5f), point(23, 18)},
        {point(30, 15.5f), point(35.5f, 15.45f)},
        {point(37, 23.5f), point(37, 31.5f), point(34.5f, 31.5f), point(34.5f, 29.65f), point(27.55f, 29.65f)},
        {point(26.25f, 29.65f), point(26.25f, 25.4f), point(21, 24), point(21, 27.2f), point(21, 36.65f)},
        {point(17.8f, 41.8f), point(22.85f, 41.6f), point(24.5f, 41.6f)},
        {point(28, 48.2f), point(31, 50.15f), point(31, 52), point(4, 52), point(2, 52.55f)},
    };
    for (std::size_t i = 0; i + 1 < doors.size(); ++i) {
        const Vec3 start = doors[i].center;
        const Vec3 destination = doors[i + 1].center;
        const Path shortest = measure(grid, world, start, destination);
        float approved = 0;
        Vec3 last = start;
        for (const Vec3 waypoint : reference[i]) {
            approved += distance(waypoint, last);
            last = waypoint;
        }
        approved += distance(last, destination);
        std::cout << 'D' << i << "-D" << i + 1 << ' ' << shortest.length << ' ' << approved << ' '
                  << (1 - shortest.length / approved) * 100 << "% shorter\n";
        if (replay) {
            auto stops = via[i];
            stops.push_back(destination);
            if (i == 7) stops.push_back(finish);
            last = i == 0 ? level.playerSpawn.position : start;
            for (const Vec3 stop : stops) {
                const auto leg = measure(grid, world, last, stop);
                for (std::size_t j = 1; j < leg.points.size(); ++j) {
                    replay << i + 1 << ' ' << leg.points[j].x << ' ' << leg.points[j].z << '\n';
                }
                last = stop;
            }
        }
    }
}

void checkCamera(const CollisionWorld& world) {
    const Vec3 repair = point(29, 27.4f, 1.3f);
    const Vec3 exhibit = point(23.9f, 42.5f, 1.3f);
    require(!world.castSegment(repair, exhibit, CollisionMask::Sight), "W2 to W6 exhibit preview is blocked");
    require(!world.castSegment(repair, exhibit, CollisionMask::Light), "Preview windows block shared gameplay light");

    constexpr Vec3 glassStart = point(13, 20, 1.25f);
    constexpr Vec3 glassEnd = point(11, 20, 1.25f);
    require(world.castSegment(glassStart, glassEnd, CollisionMask::Camera) &&
            !world.castSegment(glassStart, glassEnd, CollisionMask::Sight) &&
            !walk(world, point(13, 20), point(11, 20)), "W1 must be see-through and solid");

    const Vec3 overlook = point(17.5f, 45.45f, 1.25f);
    const Vec3 loading = point(17.5f, 46.55f, 1.25f);
    require(world.castSegment(overlook, loading, CollisionMask::Camera) &&
            !world.castSegment(overlook, loading, CollisionMask::Sight) &&
            !walk(world, point(17.5f, 45.45f), point(17.5f, 46.55f)), "W5 must be see-through and solid");

    const SceneBoxes empty;
    const CollisionWorld clear(empty);
    for (const auto& [target, yaw] : std::array<std::pair<Vec3, float>, 3>{{
             {point(-24, 6.3f, .8f), pi}, {point(13.1f, 20, .8f), pi / 2}, {point(26.5f, 47, .8f), 0}}}) {
        ThirdPersonCamera camera;
        camera.face(yaw);
        const auto initial = camera.view(target, world);
        require(distance(initial.eye, target) < distance(camera.view(target, clear).eye, target) - .25f,
                "Third-person eye failed to retract at wall/glass");
        require(!world.castSegment(target, initial.eye, CollisionMask::Camera, .18f), "Retracted eye crosses solid geometry");
        camera.orbit(0, 45);
        const auto tilted = camera.view(target, world);
        require(std::abs(tilted.forward.y - initial.forward.y) > .10f &&
                !world.castSegment(target, tilted.eye, CollisionMask::Camera, .18f), "Pitch locks or crosses solid geometry");
    }
}

void checkTracks(const LevelDefinition& level, const CollisionWorld& world) {
    require(level.coverTracks.size() == 3, "Expected the two crates and the linked lamp track");
    for (const auto& track : level.coverTracks) {
        const auto item = std::find_if(level.boxes.begin(), level.boxes.end(), [&](const SceneBox& box) { return box.id == track.entity; });
        const auto linked = track.entity == ObjectId::LampStand ? std::optional<ObjectId>{ObjectId::LampHead} : std::nullopt;
        for (const float target : {track.minX, track.maxX}) {
            const float delta = target - item->transform.center.x;
            require(std::abs(world.limitBoxTrack(track.entity, delta, linked) - delta) < .005f &&
                    (!linked || std::abs(world.limitBoxTrack(*linked, delta, track.entity) - delta) < .005f),
                    "Blocked prop track for entity " + std::to_string(static_cast<unsigned>(track.entity)));
        }
        if (track.entity == static_cast<ObjectId>(54)) {
            require(std::abs(track.maxX - track.minX - 24.f) < .005f &&
                    walk(world, point(28, 52), point(4, 52)), "Loading track or player strip is not a clear 24 m");
        }
    }
}
}

int main(int argc, char** argv) {
    try {
        require(argc >= 2 && argc <= 3, "Usage: museum_v2_geometry level-file [replay-output]");
        if (argc == 3 && std::string(argv[2]) == "--playable") {
            const auto level = umbra::loadLevel(argv[1],"museum-v2-play");
            const umbra::CollisionWorld world(level.boxes);
            checkDoors(world);
            checkTracks(level,world);
            checkSeals(level);
            return 0;
        }
        const auto level = umbra::loadLevel(argv[1], "museum-v2");
        const umbra::CollisionWorld world(level.boxes);
        require(level.regions.size() == 8 && level.guards.empty() && level.monitors.empty() && !level.light.enabled,
                "Expected eight debug spawns and no active detection");
        for (const auto& region : level.regions) {
            require(!world.overlaps({region.spawn.position, radius, standing}), "Blocked spawn for " + region.name);
        }
        std::cout << std::fixed << std::setprecision(2);
        checkDoors(world);
        checkRooms(level, world);
        checkCamera(world);
        checkTracks(level, world);
        checkPaths(level, world, argc == 3 ? argv[2] : nullptr);
        std::cout << level.boxes.size() << " entities, " << std::count_if(level.boxes.begin(), level.boxes.end(),
            [](const umbra::SceneBox& box) { return umbra::matchesMask(box.collision, umbra::CollisionMask::Solid); }) << " collision boxes\n";
    } catch (const std::exception& error) {
        std::cerr << "Museum v2: " << error.what() << '\n';
        return 1;
    }
}

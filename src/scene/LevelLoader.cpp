#include "LevelLoader.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <unordered_set>

namespace umbra {
namespace {
using Json = nlohmann::json;
constexpr float radians = 0.017453292519943295f;

class Field {
public:
    Field(const Json& value, std::string path) : value_(value), path_(std::move(path)) {}

    [[noreturn]] void fail(const char* message) const {
        throw std::runtime_error(path_ + ": " + message);
    }

    Field at(const std::string& key) const {
        const std::string child = path_ + "." + key;
        if (!value_.is_object() || !value_.contains(key)) {
            throw std::runtime_error(child + ": missing field");
        }
        return {value_.at(key), child};
    }

    Field at(std::size_t i) const { return {value_.at(i), path_ + "[" + std::to_string(i) + "]"}; }
    bool has(const char* key) const { return value_.contains(key); }
    std::size_t size() const {
        if (!value_.is_array()) {
            fail("expected an array");
        }
        return value_.size();
    }
    float number() const {
        if (!value_.is_number()) {
            fail("expected a number");
        }
        const float number = value_.get<float>();
        if (!std::isfinite(number)) {
            fail("expected a finite number");
        }
        return number;
    }
    std::uint32_t id() const {
        if (!value_.is_number_unsigned() || value_ == 0 || value_ > UINT32_MAX) {
            fail("expected a positive 32-bit ID");
        }
        return value_.get<std::uint32_t>();
    }
    bool boolean() const {
        if (!value_.is_boolean()) {
            fail("expected true or false");
        }
        return value_.get<bool>();
    }
    std::string text() const {
        if (!value_.is_string()) {
            fail("expected a string");
        }
        return value_.get<std::string>();
    }
    Vec3 vector() const {
        if (size() != 3) {
            fail("expected three coordinates");
        }
        return {at(0u).number(), at(1u).number(), at(2u).number()};
    }

private:
    const Json& value_;
    std::string path_;
};

Transform transform(const Field& field) {
    const auto extent = field.at("halfSize");
    const Vec3 size = extent.vector();
    if (size.x <= 0 || size.y <= 0 || size.z <= 0) {
        extent.fail("all half extents must be positive");
    }
    return {field.at("position").vector(), size,
            field.has("yaw") ? field.at("yaw").number() * radians : 0.0f};
}

CollisionMask collisionMask(const Field& field) {
    const auto value = field.text();
    if (value == "opaque") return CollisionMask::Opaque;
    if (value == "glass") return CollisionMask::Solid | CollisionMask::Camera;
    if (value == "none") return CollisionMask::None;
    field.fail("expected opaque, glass, or none");
}

Vec3 lightDirection(const Field& field) {
    const auto direction = field.vector();
    const float length = std::hypot(direction.x, direction.y, direction.z);
    if (!(length > 0.0f) || !std::isfinite(length)) {
        field.fail("expected a nonzero direction");
    }
    return {direction.x / length, direction.y / length, direction.z / length};
}

void readLightOutput(const Field& field, SceneLight& light) {
    light.intensity = field.at("intensity").number();
    if (light.intensity < 0.0f) field.at("intensity").fail("expected a nonnegative intensity");
    light.enabled = field.at("enabled").boolean();
    if (field.has("color")) {
        const auto color = field.at("color");
        light.color = color.vector();
        if (std::min({light.color.x, light.color.y, light.color.z}) < 0.0f ||
            std::max({light.color.x, light.color.y, light.color.z}) > 1.0f) {
            color.fail("expected linear RGB in [0, 1]");
        }
    }
}

SceneLight readSpotlight(const Field& field) {
    SceneLight light;
    const float inner = field.at("innerAngle").number();
    const float outer = field.at("outerAngle").number();
    if (!(inner >= 0.0f && inner < outer && outer < 90.0f)) {
        field.at("outerAngle").fail("expected 0 <= innerAngle < outerAngle < 90 degrees");
    }
    light.innerAngle = inner * radians;
    light.outerAngle = outer * radians;
    light.range = field.at("range").number();
    if (light.range <= 0.20f) field.at("range").fail("expected range greater than 0.20 m");
    readLightOutput(field, light);
    return light;
}

LevelDefinition decodeLevel(const Field& level) {
    LevelDefinition definition{};
    std::unordered_set<std::uint32_t> ids;
    std::unordered_set<std::uint32_t> exhibits;
    const auto entities = level.at("entities");
    for (std::size_t i = 0; i < entities.size(); ++i) {
        const auto entity = entities.at(i);
        const auto id = entity.at("id").id();
        if (!ids.insert(id).second) {
            entity.at("id").fail("duplicate ID");
        }
        const float brightness = entity.at("brightness").number();
        if (brightness < 0 || brightness > 1) {
            entity.at("brightness").fail("expected a value in [0, 1]");
        }
        const auto mask = collisionMask(entity.at("collision"));
        definition.boxes.push_back({static_cast<ObjectId>(id), transform(entity), brightness, mask,
                                    mask == (CollisionMask::Solid | CollisionMask::Camera) ? 0.32f : 1.0f});
        auto& appearance = definition.boxes.back();
        if (entity.has("visualOnly")) {
            appearance.visualOnly = entity.at("visualOnly").boolean();
            if (appearance.visualOnly && mask != CollisionMask::None) {
                entity.at("visualOnly").fail("decorations must use collision none");
            }
        }
        if (entity.has("cutawayAbove")) appearance.cutawayAbove = entity.at("cutawayAbove").boolean();
        if (entity.has("mesh")) {
            const auto field = entity.at("mesh");
            const auto name = field.text();
            const auto found = std::find(meshNames.begin(), meshNames.end(), name);
            if (found == meshNames.end()) field.fail("unknown mesh");
            appearance.mesh = static_cast<MeshKind>(found - meshNames.begin());
        }
        if (entity.has("material")) {
            const auto field = entity.at("material");
            const auto name = field.text();
            const auto found = std::find(materialNames.begin(), materialNames.end(), name);
            if (found == materialNames.end()) field.fail("unknown material");
            appearance.material = static_cast<MaterialKind>(found - materialNames.begin());
        }
        if (entity.has("coverTrack")) {
            const auto track = entity.at("coverTrack");
            const float minX = track.at("minX").number();
            const float maxX = track.at("maxX").number();
            const auto& box = definition.boxes.back();
            if (minX >= maxX || box.transform.center.x < minX || box.transform.center.x > maxX ||
                !matchesMask(mask, CollisionMask::Solid) || !matchesMask(mask, CollisionMask::Sight)) {
                track.fail("expected a valid horizontal track for a solid, sight-blocking box");
            }
            definition.coverTracks.push_back({box.id, minX, maxX});
        }
        if (entity.has("exhibit") && entity.at("exhibit").boolean()) {
            exhibits.insert(id);
        }
    }
    for (const auto required : {ObjectId::Ground, ObjectId::Crate, ObjectId::LampStand, ObjectId::LampHead}) {
        if (ids.count(static_cast<std::uint32_t>(required)) == 0) {
            entities.fail("missing required Graybox IDs 1 (ground), 2 (crate), 3 (lamp stand), or 4 (lamp head)");
        }
    }
    const auto objective = level.at("objective");
    const auto exhibitId = objective.at("exhibit").id();
    if (exhibits.count(exhibitId) == 0) {
        objective.at("exhibit").fail("expected a reference to an exhibit entity");
    }
    definition.objective = static_cast<ObjectId>(exhibitId);
    if (objective.has("caseSwitch")) {
        const auto device = objective.at("caseSwitch").id();
        if (!ids.count(device) || !ids.count(static_cast<std::uint32_t>(ObjectId::DisplayGlass))) {
            objective.fail("case switch and display glass must reference scene entities");
        }
        definition.caseSwitch = static_cast<ObjectId>(device);
    }
    definition.exit = transform(level.at("exit"));
    const auto spawn = level.at("playerSpawn");
    definition.playerSpawn = {spawn.at("position").vector(), spawn.at("yaw").number() * radians};
    if (level.has("regions")) {
        const auto regions = level.at("regions");
        std::unordered_set<std::string> names;
        std::unordered_set<std::uint32_t> regionGeometry;
        for (std::size_t i = 0; i < regions.size(); ++i) {
            const auto region = regions.at(i);
            auto name = region.at("name").text();
            if (name.empty() || !names.insert(name).second) {
                region.at("name").fail("expected a unique nonempty region name");
            }
            LevelRegion entry{std::move(name), {region.at("position").vector(), region.at("yaw").number() * radians}, {}};
            if (region.has("geometry")) {
                const auto geometry = region.at("geometry");
                for (std::size_t j = 0; j < geometry.size(); ++j) {
                    const auto reference = geometry.at(j);
                    const auto id = reference.id();
                    if (!ids.count(id) || !regionGeometry.insert(id).second) {
                        reference.fail("expected an existing entity used by only one region");
                    }
                    entry.geometry.push_back(static_cast<ObjectId>(id));
                }
            }
            definition.regions.push_back(std::move(entry));
        }
    }

    const auto lights = level.at("lights");
    if (lights.size() != 1) {
        lights.fail("expected exactly one spotlight");
    }
    const auto light = lights.at(0u);
    if (light.at("source").id() != static_cast<std::uint32_t>(ObjectId::LampHead)) {
        light.at("source").fail("expected a reference to the lamp head");
    }
    definition.light = readSpotlight(light);
    definition.light.source = ObjectId::LampHead;
    definition.light.direction = lightDirection(light.at("direction"));
    if (level.has("accent")) {
        const auto field = level.at("accent");
        const auto id = static_cast<ObjectId>(field.at("source").id());
        const auto source = std::find_if(definition.boxes.begin(), definition.boxes.end(),
            [id](const SceneBox& box) { return box.id == id; });
        if (source == definition.boxes.end()) field.at("source").fail("unknown wall lamp fixture");
        SceneLight output;
        readLightOutput(field, output);
        const float range = field.at("range").number();
        const float distance = field.at("wallDistance").number();
        if (range <= 0 || distance <= 0 || distance >= range) field.fail("invalid wall lamp reach or wall clearance");
        const Vec3 color = output.enabled ? output.color : Vec3{};
        definition.accent = WallLamp{source->transform.center,
            {color.x * output.intensity, color.y * output.intensity, color.z * output.intensity},
            lightDirection(field.at("wallNormal")), range, distance};
    }
    if (level.has("moon")) {
        const auto field = level.at("moon");
        SceneLight moon;
        moon.direction = lightDirection(field.at("direction"));
        readLightOutput(field, moon);
        if (field.has("visualIntensityScale")) {
            moon.visualIntensityScale = field.at("visualIntensityScale").number();
            if (moon.visualIntensityScale < 0.0f || moon.visualIntensityScale > 8.0f) {
                field.at("visualIntensityScale").fail("expected a visual scale in [0, 8]");
            }
        }
        moon.directional = true;
        const auto ground = std::find_if(definition.boxes.begin(), definition.boxes.end(),
            [](const SceneBox& box) { return box.id == ObjectId::Ground; })->transform;
        const float radius = std::hypot(ground.halfSize.x, ground.halfSize.z, 4.0f);
        moon.position = {ground.center.x, ground.center.y + 2.0f, ground.center.z};
        moon.range = 2.0f * radius;
        definition.moon = moon;
    }

    const auto guards = level.at("guards");
    int flashlightCount = 0;
    for (std::size_t i = 0; i < guards.size(); ++i) {
        const auto guard = guards.at(i);
        const auto id = guard.at("id").id();
        if (!ids.insert(id).second) {
            guard.at("id").fail("duplicate ID");
        }
        const auto route = guard.at("waypoints");
        if (route.size() == 0) {
            route.fail("expected at least one waypoint");
        }
        GuardRoute guardRoute{id, {}};
        for (std::size_t j = 0; j < route.size(); ++j) {
            guardRoute.waypoints.push_back(route.at(j).vector());
        }
        if (guard.has("flashlight")) {
            const auto field = guard.at("flashlight");
            if (++flashlightCount > maxExposureLights - 2) field.fail("too many guard flashlights");
            const float pitch = field.at("downAngle").number();
            if (pitch < 0.0f || pitch >= 90.0f) field.at("downAngle").fail("expected 0 <= angle < 90 degrees");
            auto flashlight = readSpotlight(field);
            flashlight.direction = {0.0f, -std::sin(pitch * radians), std::cos(pitch * radians)};
            guardRoute.flashlight = flashlight;
        }
        definition.guards.push_back(std::move(guardRoute));
    }
    std::unordered_set<std::uint32_t> monitorIds;
    if (level.has("monitors")) {
        const auto monitors = level.at("monitors");
        if (monitors.size() > maxMonitorLights) monitors.fail("at most two monitors can be rendered per level");
        for (std::size_t i = 0; i < monitors.size(); ++i) {
            const auto field = monitors.at(i);
            const auto id = field.at("id").id();
            if (!ids.insert(id).second) {
                field.at("id").fail("duplicate ID");
            }
            const auto direction = field.at("direction").vector();
            const float length = std::hypot(direction.x, direction.y, direction.z);
            if (!(length > 0.0f) || !std::isfinite(length)) {
                field.at("direction").fail("expected a nonzero direction");
            }
            const float angle = field.at("halfAngle").number();
            const float range = field.at("range").number();
            if (angle <= 0.0f || angle >= 90.0f) field.at("halfAngle").fail("expected 0 < angle < 90 degrees");
            if (range <= 0.0f) field.at("range").fail("expected a positive distance");
            monitorIds.insert(id);
            definition.monitors.push_back({id, field.at("position").vector(),
                {direction.x / length, direction.y / length, direction.z / length},
                angle * radians, range, field.at("enabled").boolean()});
        }
    }
    if (level.has("switches")) {
        const auto switches = level.at("switches");
        std::unordered_set<std::uint32_t> switchEntities;
        for (std::size_t i = 0; i < switches.size(); ++i) {
            const auto field = switches.at(i);
            const auto entity = static_cast<ObjectId>(field.at("entity").id());
            const auto monitor = field.at("monitor").id();
            const float seconds = field.at("seconds").number();
            const auto box = std::find_if(definition.boxes.begin(), definition.boxes.end(),
                [entity](const SceneBox& entry) { return entry.id == entity; });
            if (box == definition.boxes.end() || !switchEntities.insert(static_cast<std::uint32_t>(entity)).second) {
                field.at("entity").fail("expected a unique switch entity reference");
            }
            if (monitorIds.count(monitor) == 0) field.at("monitor").fail("unknown monitor");
            if (seconds <= 0.0f) field.at("seconds").fail("expected a positive shutdown time");
            definition.switches.push_back({entity, monitor, seconds});
        }
    }
    return definition;
}
}

LevelDefinition loadLevel(const std::filesystem::path& path, const std::string& name) {
    const std::string label = path.u8string() + " [" + name + "]";
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error(label + ": cannot open level file");
    }
    try {
        const Json document = Json::parse(input);
        return decodeLevel(Field(document, label).at("levels").at(name));
    } catch (const Json::exception& error) {
        throw std::runtime_error(label + ": JSON: " + error.what());
    }
}
}

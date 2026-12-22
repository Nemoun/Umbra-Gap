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

RegionLook readLook(const Field& field) {
    const auto color = [](const Field& entry) {
        const Vec3 value = entry.vector();
        if (std::min({value.x, value.y, value.z}) < 0 || std::max({value.x, value.y, value.z}) > 1)
            entry.fail("expected linear RGB in [0, 1]");
        return value;
    };
    const auto scalar = [&](const char* name, float maximum) {
        const auto entry = field.at(name);
        const float value = entry.number();
        if (value < 0 || value > maximum) entry.fail("look parameter outside its supported range");
        return value;
    };
    const auto palette = field.at("palette");
    if (palette.size() != 4) palette.fail("expected four palette colors");
    Environment environment = Environment::Gallery;
    if (field.has("environment")) {
        const auto name = field.at("environment").text();
        const auto it = std::find(environmentNames.begin(), environmentNames.end(), name);
        if (it == environmentNames.end()) field.at("environment").fail("unknown reflection environment");
        environment = static_cast<Environment>(it - environmentNames.begin());
    }
    return {color(field.at("ambient")), scalar("ambientStrength", 2),
            color(field.at("zenith")), color(field.at("horizon")), color(field.at("ground")),
            color(field.at("fog")), scalar("fogDensity", 0.05f), scalar("exposure", 2),
            scalar("saturation", 2), scalar("bloom", 0.5f),
            {color(palette.at(0u)), color(palette.at(1u)), color(palette.at(2u)), color(palette.at(3u))},
            environment, environment, 0,
            field.has("balance") ? color(field.at("balance")) : Vec3{.5f,.5f,.5f},
            field.has("contrast") ? scalar("contrast",.5f) : 0.f};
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
        if (entity.has("lookSurface")) {
            const auto field = entity.at("lookSurface");
            const auto name = field.text();
            const auto role = std::find(lookSurfaceNames.begin(), lookSurfaceNames.end(), name);
            if (role == lookSurfaceNames.end()) field.fail("unknown look surface");
            appearance.lookSurface = static_cast<LookSurface>(role - lookSurfaceNames.begin());
        }
        if (entity.has("visualOnly")) {
            appearance.visualOnly = entity.at("visualOnly").boolean();
            if (appearance.visualOnly && mask != CollisionMask::None) {
                entity.at("visualOnly").fail("decorations must use collision none");
            }
        }
        if (entity.has("cutawayAbove")) appearance.cutawayAbove = entity.at("cutawayAbove").boolean();
        if (entity.has("proxyOnly")) {
            appearance.proxyOnly = entity.at("proxyOnly").boolean();
            if (appearance.proxyOnly && mask != CollisionMask::Opaque) entity.at("proxyOnly").fail("Expected solid shadow proxy");
        }
        if (entity.has("decoration")) {
            const auto d = entity.at("decoration");
            const auto mesh = d.at("mesh").text();
            const auto distance = d.at("maxDistance").number();
            const auto palette = d.at("palette").number();
            const auto swatch = d.at("swatch").number();
            const auto batch = d.at("batch").number();
            const auto validIndex = [](float value, int low, int high) {
                return value >= low && value <= high && std::floor(value) == value;
            };
            if (!appearance.visualOnly || mesh.empty() || mesh.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != mesh.npos ||
                distance <= 0 || distance > 100 || !validIndex(palette, 0, 7) ||
                !validIndex(swatch, -1, 31) || !validIndex(batch, 1, 4))
                d.fail("Invalid P4 decoration");
            appearance.decoration = {mesh, distance, static_cast<int>(palette),
                                     static_cast<int>(swatch), static_cast<int>(batch)};
            if (d.has("fountainWater")) {
                const auto field = d.at("fountainWater");
                if (mesh != "poly-fountain" || d.has("opacity"))
                    field.fail("Expected water on an opaque Poly Fountain");
                appearance.decoration->fountainWater = field.boolean();
            }
            if (d.has("emissiveSwatch")) {
                const auto field = d.at("emissiveSwatch");
                const float index = field.number();
                if (!validIndex(index, 0, 31) || swatch >= 0 || d.has("opacity"))
                    field.fail("Expected an emissive material swatch on an opaque decoration");
                appearance.decoration->emissiveSwatch = static_cast<int>(index);
            }
            if (d.has("opacity")) {
                const float alpha = d.at("opacity").number();
                if (mesh != "bevel" || alpha <= 0 || alpha >= 1) d.at("opacity").fail("Expected a translucent bevel pane");
                appearance.opacity = alpha;
                appearance.material = MaterialKind::Glass;
            }
        }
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
            if (region.has("bounds")) {
                const auto bounds = region.at("bounds");
                for (std::size_t j = 0; j < bounds.size(); ++j) entry.bounds.push_back(transform(bounds.at(j)));
            }
            const auto readSlots = [&](const char* key, auto& slots, std::size_t capacity) {
                if (!region.has(key)) return;
                const auto values = region.at(key);
                if (values.size() > capacity) values.fail("region exceeds its light slot budget");
                for (std::size_t j = 0; j < values.size(); ++j) {
                    const auto id = values.at(j).id();
                    if (std::find(slots.begin(), slots.end(), id) != slots.end()) values.fail("duplicate regional slot ID");
                    slots.push_back(id);
                }
            };
            readSlots("lights", entry.lights, maxExposureLights);
            readSlots("monitors", entry.monitors, maxMonitorLights);
            if (region.has("moonBounds")) entry.moonBounds = transform(region.at("moonBounds"));
            if (region.has("transition")) entry.transition = region.at("transition").boolean();
            if (region.has("look")) entry.look = readLook(region.at("look"));
            if (region.has("lookTransition")) {
                const auto field = region.at("lookTransition");
                const Vec3 axis = field.at("axis").vector();
                if (!entry.transition || entry.bounds.size() != 1 || axis.y != 0 ||
                    std::abs(axis.x) + std::abs(axis.z) != 1 || axis.x * axis.z != 0)
                    field.fail("expected one doorway bound and a signed horizontal unit axis");
                entry.lookTransition = {field.at("from").text(), field.at("to").text(), axis};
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
    definition.light.id = static_cast<std::uint32_t>(ObjectId::LampHead);
    definition.light.volumetric = true;
    definition.light.direction = lightDirection(light.at("direction"));
    if (level.has("protectedLights")) definition.protectedLights = level.at("protectedLights").boolean();
    if (level.has("regionalLights")) {
        const auto field = level.at("regionalLights");
        std::unordered_set<std::uint32_t> fixtures;
        for (std::size_t i = 0; i < field.size(); ++i) {
            const auto entry = field.at(i);
            auto lamp = readSpotlight(entry);
            lamp.id = entry.at("id").id();
            if (!ids.insert(lamp.id).second) entry.at("id").fail("duplicate ID");
            lamp.position = entry.at("position").vector();
            lamp.direction = lightDirection(entry.at("direction"));
            lamp.wallLamp = entry.has("wallLamp") && entry.at("wallLamp").boolean();
            lamp.volumetric = !lamp.wallLamp;
            if (entry.has("breakableFixture")) {
                const auto fixture = entry.at("breakableFixture");
                const auto id = fixture.id();
                const auto target = static_cast<ObjectId>(id);
                const auto box = std::find_if(definition.boxes.begin(), definition.boxes.end(),
                    [target](const SceneBox& candidate) { return candidate.id == target; });
                if (box == definition.boxes.end() || !matchesMask(box->collision, CollisionMask::Solid) ||
                    target == ObjectId::LampHead || !fixtures.insert(id).second) {
                    fixture.fail("expected a unique solid regional lamp fixture");
                }
                lamp.breakableFixture = target;
            }
            definition.regionalLights.push_back(lamp);
        }
    }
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
        moon.id = field.has("id") ? field.at("id").id() : 9001;
        if (field.has("id") && !ids.insert(moon.id).second) field.at("id").fail("duplicate ID");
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
        if (guard.has("initialYaw")) guardRoute.initialYaw = guard.at("initialYaw").number() * radians;
        if (guard.has("hearingDistance")) {
            guardRoute.hearingDistance = guard.at("hearingDistance").number();
            if (guardRoute.hearingDistance < 0.0f) guard.at("hearingDistance").fail("expected a nonnegative distance");
        }
        if (guard.has("hearingOccluded")) guardRoute.hearingOccluded = guard.at("hearingOccluded").boolean();
        for (std::size_t j = 0; j < route.size(); ++j) {
            guardRoute.waypoints.push_back(route.at(j).vector());
        }
        if (guard.has("flashlight")) {
            const auto field = guard.at("flashlight");
            if (++flashlightCount > maxExposureLights - 2) field.fail("too many guard flashlights");
            const float pitch = field.at("downAngle").number();
            if (pitch < 0.0f || pitch >= 90.0f) field.at("downAngle").fail("expected 0 <= angle < 90 degrees");
            auto flashlight = readSpotlight(field);
            flashlight.id = id;
            flashlight.handheld = true;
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
    std::unordered_set<std::uint32_t> lightIds{definition.light.id};
    if (definition.moon) lightIds.insert(definition.moon->id);
    for (const auto& entry : definition.regionalLights) lightIds.insert(entry.id);
    for (const auto& guard : definition.guards) if (guard.flashlight) lightIds.insert(guard.id);
    for (const auto& region : definition.regions) {
        for (const auto id : region.lights) if (!lightIds.count(id)) level.fail("region references an unknown exposure light");
        for (const auto id : region.monitors) if (!monitorIds.count(id)) level.fail("region references an unknown monitor");
        if ((!region.lights.empty() || !region.monitors.empty()) && region.bounds.empty()) level.fail("regional slots need walkable bounds");
        if (region.transition && region.bounds.empty()) level.fail("a regional transition needs an aperture bound");
        if (region.lookTransition) {
            const auto hasLook = [&](const std::string& name) {
                return std::any_of(definition.regions.begin(), definition.regions.end(),
                    [&](const LevelRegion& target) { return name == target.name && target.look && !target.transition; });
            };
            if (!hasLook(region.lookTransition->from) || !hasLook(region.lookTransition->to) ||
                region.lookTransition->from == region.lookTransition->to)
                level.fail("look transition must connect two distinct regional looks");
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

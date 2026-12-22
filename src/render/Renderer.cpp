#include "Renderer.hpp"

#include "../gameplay/GuardAI.hpp"

#include "../app/ThirdPersonCamera.hpp"
#include "../scene/SceneSnapshot.hpp"

#include <GL/glew.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <map>
#include <stdexcept>
#include <vector>

namespace umbra {
namespace {
struct Vertex {
    float position[3];
    float color[3];
    float normal[3];
};

constexpr float halfExtent = 1.0f;
constexpr float background[3] = {0.125f, 0.25f, 0.375f};
constexpr float front[3] = {0.25f, 0.8f, 0.7f};
constexpr float back[3] = {0.8f, 0.25f, 0.45f};

constexpr Vertex vertex(float x, float y, float z, const float (&color)[3]) {
    return {{x, y, z}, {color[0], color[1], color[2]}, {}};
}

constexpr std::array<Vertex, 24> cubeVertices() {
    constexpr float left[3] = {0.35f, 0.48f, 0.8f};
    constexpr float right[3] = {0.94f, 0.63f, 0.29f};
    constexpr float top[3] = {0.58f, 0.68f, 0.93f};
    constexpr float bottom[3] = {0.32f, 0.42f, 0.55f};
    std::array<Vertex, 24> mesh{{
        vertex(-halfExtent, -halfExtent,  halfExtent, front), vertex(halfExtent, -halfExtent,  halfExtent, front),
        vertex( halfExtent,  halfExtent,  halfExtent, front), vertex(-halfExtent, halfExtent,  halfExtent, front),
        vertex(-halfExtent, -halfExtent, -halfExtent, left),  vertex(-halfExtent, -halfExtent, halfExtent, left),
        vertex(-halfExtent,  halfExtent,  halfExtent, left),  vertex(-halfExtent,  halfExtent, -halfExtent, left),
        vertex(halfExtent, -halfExtent,  halfExtent, right),  vertex(halfExtent, -halfExtent, -halfExtent, right),
        vertex(halfExtent,  halfExtent, -halfExtent, right),  vertex(halfExtent,  halfExtent,  halfExtent, right),
        vertex(-halfExtent, halfExtent,  halfExtent, top),    vertex(halfExtent, halfExtent,  halfExtent, top),
        vertex( halfExtent, halfExtent, -halfExtent, top),    vertex(-halfExtent, halfExtent, -halfExtent, top),
        vertex(-halfExtent, -halfExtent, -halfExtent, bottom), vertex(halfExtent, -halfExtent, -halfExtent, bottom),
        vertex( halfExtent, -halfExtent,  halfExtent, bottom), vertex(-halfExtent, -halfExtent, halfExtent, bottom),
        vertex(halfExtent, -halfExtent, -halfExtent, back),   vertex(-halfExtent, -halfExtent, -halfExtent, back),
        vertex(-halfExtent, halfExtent, -halfExtent, back),   vertex(halfExtent, halfExtent, -halfExtent, back),
    }};
    constexpr float normals[6][3] = {
        {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, -1}
    };
    for (std::size_t i = 0; i < mesh.size(); ++i) {
        for (std::size_t axis = 0; axis < 3; ++axis) {
            mesh[i].normal[axis] = normals[i / 4][axis];
        }
    }
    return mesh;
}

constexpr std::array<GLushort, 36> cubeIndices() {
    std::array<GLushort, 36> indices{};
    for (GLushort face = 0; face < 6; ++face) {
        const GLushort base = face * 4;
        indices[face * 6] = base;
        indices[face * 6 + 1] = base + 1;
        indices[face * 6 + 2] = base + 2;
        indices[face * 6 + 3] = base;
        indices[face * 6 + 4] = base + 2;
        indices[face * 6 + 5] = base + 3;
    }
    return indices;
}

constexpr auto vertices = cubeVertices();
constexpr auto indices = cubeIndices();

bool matchesColor(const unsigned char* pixel, const float (&expected)[3]) {
    for (std::size_t channel = 0; channel < 3; ++channel) {
        if (std::abs(pixel[channel] - expected[channel] * 255.0f) > 2.0f) {
            return false;
        }
    }
    return true;
}

void expectPixelColor(int x, int y, const float (&expected)[3], const char* message) {
    std::array<unsigned char, 4> pixel{};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
    if (!matchesColor(pixel.data(), expected)) {
        throw std::runtime_error(message);
    }
}

int frontPixelCount(int x, int y, int width, int height) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
    glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    int count = 0;
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        count += matchesColor(pixels.data() + i, front);
    }
    return count;
}

void setVector(int location, Vec3 value) {
    glUniform3f(location, value.x, value.y, value.z);
}

float dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3 normalized(Vec3 value) {
    const float length = std::sqrt(dot(value, value));
    return {value.x / length, value.y / length, value.z / length};
}

using Matrix4 = std::array<float, 16>;
constexpr float cameraFocal = CameraView::focal;
constexpr float cameraNear = CameraView::nearPlane;
constexpr float cameraFar = CameraView::farPlane;

Matrix4 viewProjection(const CameraView& view, float aspect, float focal,
                       float nearPlane, float farPlane) {
    const float x = focal / aspect;
    const float z = (farPlane + nearPlane) / (farPlane - nearPlane);
    const float eyeDepth = -dot(view.forward, view.eye);
    const float depthOffset = 2.0f * farPlane * nearPlane / (farPlane - nearPlane);
    // OpenGL expects columns in memory. Clip W is the distance along view.forward.
    return {
        x * view.right.x, focal * view.up.x, z * view.forward.x, view.forward.x,
        x * view.right.y, focal * view.up.y, z * view.forward.y, view.forward.y,
        x * view.right.z, focal * view.up.z, z * view.forward.z, view.forward.z,
        -x * dot(view.right, view.eye), -focal * dot(view.up, view.eye),
        z * eyeDepth - depthOffset, eyeDepth
    };
}

ShadowMatrix lightProjection(const SceneLight& light, bool monitor) {
    const Vec3 forward = normalized(light.direction);
    const Vec3 referenceUp = std::abs(forward.y) > 0.99f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
    const Vec3 right = normalized(cross(forward, referenceUp));
    const CameraView lightView{light.position, right, cross(right, forward), forward};
    if (!light.directional) {
        const float nearPlane = monitor ? std::min(0.04f, light.range * 0.1f) : spotlightNearPlane;
        return viewProjection(lightView, 1.0f, 1.0f / std::tan(light.outerAngle), nearPlane, light.range);
    }

    // Position is the center of the orthographic volume for a directional light.
    const float inverseRadius = 2.0f / light.range;
    const Vec3 up = lightView.up;
    return {right.x * inverseRadius, up.x * inverseRadius, forward.x * inverseRadius, 0.0f,
            right.y * inverseRadius, up.y * inverseRadius, forward.y * inverseRadius, 0.0f,
            right.z * inverseRadius, up.z * inverseRadius, forward.z * inverseRadius, 0.0f,
            -dot(right, light.position) * inverseRadius, -dot(up, light.position) * inverseRadius,
            -dot(forward, light.position) * inverseRadius, 1.0f};
}

bool intersectsShadowVolume(const ShadowMatrix& matrix, const Transform& box) {
    const float cosine = std::cos(box.yaw);
    const float sine = std::sin(box.yaw);
    // Extract inward-facing clip planes and test the full oriented box against each one.
    for (int row = 0; row < 3; ++row) {
        for (const float sign : {-1.0f, 1.0f}) {
            const Vec3 normal{matrix[3] + sign * matrix[row], matrix[7] + sign * matrix[4 + row],
                              matrix[11] + sign * matrix[8 + row]};
            const float offset = matrix[15] + sign * matrix[12 + row];
            const float support = box.halfSize.x * std::abs(normal.x * cosine - normal.z * sine) +
                                  box.halfSize.y * std::abs(normal.y) +
                                  box.halfSize.z * std::abs(normal.x * sine + normal.z * cosine);
            if (dot(normal, box.center) + offset + support < -0.001f) return false;
        }
    }
    return true;
}

bool sameTransform(const Transform& a, const Transform& b) {
    return a.center.x == b.center.x && a.center.y == b.center.y && a.center.z == b.center.z &&
           a.halfSize.x == b.halfSize.x && a.halfSize.y == b.halfSize.y && a.halfSize.z == b.halfSize.z &&
           a.yaw == b.yaw;
}

}

Renderer::BoxUniforms::BoxUniforms(const ShaderProgram& program)
    : center(program.uniformLocation("uCenter")),
      halfSize(program.uniformLocation("uHalfSize")),
      rotation(program.uniformLocation("uRotation")),
      pitch(program.uniformLocation("uPitch")) {}

Renderer::Renderer(const std::filesystem::path& assetRoot)
    : shader_(assetRoot / "shaders/forward/cube.vert", assetRoot / "shaders/forward/cube.frag",
              assetRoot / "shaders/common/lighting.glsl", assetRoot / "shaders/common/wind.glsl"),
      depthShader_(assetRoot / "shaders/forward/cube.vert", assetRoot / "shaders/shadow/depth.frag",
                   {}, assetRoot / "shaders/common/wind.glsl"),
      debugShader_(assetRoot / "shaders/shadow/debug.vert", assetRoot / "shaders/shadow/debug.frag"),
      vaseShader_(assetRoot / "shaders/ui/vase.vert", assetRoot / "shaders/ui/vase.frag"),
      environmentShader_(assetRoot / "shaders/forward/environment.vert", assetRoot / "shaders/forward/environment.frag",
                         {}, assetRoot / "shaders/common/wind.glsl"),
      envMatrix_(environmentShader_.uniformLocation("uMatrix")),
      envRight_(environmentShader_.uniformLocation("uRight")),
      envUp_(environmentShader_.uniformLocation("uUp")),
      envClock_(environmentShader_.uniformLocation("uTime")),
      envOrigin_(environmentShader_.uniformLocation("uOrigin")),
      envKind_(environmentShader_.uniformLocation("uKind")),
      envDepth_(environmentShader_.uniformLocation("uDepth")),
      envClip_(environmentShader_.uniformLocation("uClip")),
      envWind_(environmentShader_.uniformLocation("uWind")),
      envShadow_(environmentShader_.uniformLocation("uShadows")),
      envMoonMatrix_(environmentShader_.uniformLocation("uMoonMatrix")),
      envMoonSlot_(environmentShader_.uniformLocation("uMoonSlot")),
      envMoonRay_(environmentShader_.uniformLocation("uMoonRay")),
      lightProbePass_(assetRoot),
      volumetricPass_(assetRoot),
      postProcess_(assetRoot),
      art_(assetRoot),
      lightUniforms_(shader_, true),
      boxUniforms_(shader_),
      depthBoxUniforms_(depthShader_),
      viewProjectionLocation_(shader_.uniformLocation("uViewProjection")),
      depthViewProjectionLocation_(depthShader_.uniformLocation("uViewProjection")),
      brightnessLocation_(shader_.uniformLocation("uBrightness")),
      tintLocation_(shader_.uniformLocation("uTint")),
      opacityLocation_(shader_.uniformLocation("uOpacity")),
      useLightingLocation_(shader_.uniformLocation("uUseLighting")),
      hdrLocation_(shader_.uniformLocation("uHdr")),
      separateAmbientLocation_(shader_.uniformLocation("uSeparateAmbient")),
      emissionLocation_(shader_.uniformLocation("uEmission")),
      cameraLocation_(shader_.uniformLocation("uCamera")),
      accentPosition_(shader_.uniformLocation("uAccentPositionRange")),
      accentRadiance_(shader_.uniformLocation("uAccentRadiance")),
      accentWall_(shader_.uniformLocation("uAccentWall")),
      useMaterialLocation_(shader_.uniformLocation("uUseMaterial")),
      artMoonLocation_(shader_.uniformLocation("uArtMoon")),
      printedLocation_(shader_.uniformLocation("uPrinted")),
      courtyardGroundLocation_(shader_.uniformLocation("uCourtyardGround")),
      worldPavingLocation_(shader_.uniformLocation("uWorldPaving")),
      surfaceLocation_(shader_.uniformLocation("uSurface")),
      lookLocation_(shader_.uniformLocation("uRegionalLook")),
      lookTintLocation_(shader_.uniformLocation("uLookTint")),
      lookAmbientLocation_(shader_.uniformLocation("uLookAmbient")),
      lookBounceLocation_(shader_.uniformLocation("uLookBounce")),
      actorRimLocation_(shader_.uniformLocation("uActorRim")),
      objectWoodLocation_(shader_.uniformLocation("uObjectWood")),
      finishLocation_(shader_.uniformLocation("uFinish")),
      finishOptionsLocation_(shader_.uniformLocation("uFinishOptions")),
      breezeLocation_(shader_.uniformLocation("uBreeze")),
      plantLocation_(shader_.uniformLocation("uPlant")),
      decoratingLocation_(shader_.uniformLocation("uDecorating")),
      decorEmissionSwatchLocation_(shader_.uniformLocation("uDecorEmissionSwatch")),
      fountainWaterLocation_(shader_.uniformLocation("uFountainWater")),
      waterTimeLocation_(shader_.uniformLocation("uWaterTime")),
      roughnessMaskLocation_(shader_.uniformLocation("uRoughnessMask")),
      displayFinishLocation_(shader_.uniformLocation("uDisplayFinish")),
      environmentLocation_(shader_.uniformLocation("uGalleryProbe")),
      reflectionMixLocation_(shader_.uniformLocation("uReflectionMix")),
      debugDepthRangeLocation_(debugShader_.uniformLocation("uDepthRange")),
      debugDepthLayerLocation_(debugShader_.uniformLocation("uDepthLayer")) {
    const int debugDepthLocation = debugShader_.uniformLocation("uShadowDepth");
    debugShader_.bind();
    glUniform1i(debugDepthLocation, 0);
    shader_.bind();
    glUniform1i(shader_.uniformLocation("uDecorPalette"), 9);
    glUniform1i(shader_.uniformLocation("uLayers"), 10);
    glUniform1i(shader_.uniformLocation("uAlbedo"), 5);
    glUniform1i(shader_.uniformLocation("uNormalMap"), 6);

    glUniform1i(shader_.uniformLocation("uGallery"), 7);
    glUniform1i(shader_.uniformLocation("uNextEnvironment"), 11);
    glUniform1i(shader_.uniformLocation("uMoonDepth"), 8);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    glGenVertexArrays(1, &vertexArray_);
    glGenBuffers(1, &vertexBuffer_);
    glGenBuffers(1, &indexBuffer_);
    glBindVertexArray(vertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, color)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}

Renderer::~Renderer() {
    glDeleteVertexArrays(1, &vertexArray_);
    glDeleteBuffers(1, &indexBuffer_);
    glDeleteBuffers(1, &vertexBuffer_);
}

void Renderer::beginFrame(int width, int height, const CameraView& view) const {
    glClearColor(background[0], background[1], background[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    prepareGeometry(width, height, view, false);
}

void Renderer::prepareGeometry(int width, int height, const CameraView& view, bool hdr) const {
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    shader_.bind();
    const auto projection = viewProjection(view, static_cast<float>(width) / height, cameraFocal, cameraNear, cameraFar);
    glUniformMatrix4fv(viewProjectionLocation_, 1, GL_FALSE, projection.data());
    glUniform1i(useLightingLocation_, GL_FALSE);
    glUniform1i(useMaterialLocation_, GL_FALSE);
    glUniform1i(decoratingLocation_, GL_FALSE);
    glUniform1i(finishLocation_, -1);
    glUniform1i(lookLocation_, GL_FALSE);
    setVector(cameraLocation_, view.eye);
    glUniform4f(environmentLocation_, 0, 0, 0, 0);
    glUniform1f(reflectionMixLocation_, -1.0f);
    glUniform4f(accentPosition_, 0, 0, 0, 0);
    glUniform1i(hdrLocation_, hdr);
    glUniform1i(separateAmbientLocation_, hdr);
    glUniform3f(emissionLocation_, 0.0f, 0.0f, 0.0f);
    glUniform1f(opacityLocation_, 1.0f);
    glBindVertexArray(vertexArray_);
}

void Renderer::drawBox(Vec3 center, Vec3 halfSize, float yaw, float brightness, Vec3 tint) const {
    glUniform1i(useMaterialLocation_, GL_FALSE);
    glUniform1f(brightnessLocation_, brightness);
    setVector(tintLocation_, tint);
    if (look_) setVector(lookTintLocation_, {1, 1, 1});
    drawGeometry({center, halfSize, yaw}, boxUniforms_);
}

void Renderer::setPose(const Transform& transform, const BoxUniforms& uniforms, float pitch) const {
    setVector(uniforms.center, transform.center);
    setVector(uniforms.halfSize, transform.halfSize);
    glUniform2f(uniforms.rotation, std::cos(transform.yaw), std::sin(transform.yaw));
    glUniform2f(uniforms.pitch, std::cos(pitch), std::sin(pitch));
}

void Renderer::drawGeometry(const Transform& transform, const BoxUniforms& uniforms) const {
    setPose(transform, uniforms);
    glBindVertexArray(vertexArray_);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_SHORT, nullptr);
}

void Renderer::drawSurface(const Transform& transform, MeshKind mesh, MaterialKind material,
                           float brightness, float pitch, Vec3 tint) const {
    const bool textured = material != MaterialKind::Graybox;
    glUniform1i(useMaterialLocation_, textured);
    glUniform1f(brightnessLocation_, brightness);
    setVector(tintLocation_, {1.0f, 1.0f, 1.0f});
    if (look_) setVector(lookTintLocation_, tint);
    if (look_ && pbrEnabled_) {
        int layer = -1;
        switch (material) {
        case MaterialKind::GalleryAshlar: layer = 0; break;
        case MaterialKind::Plaster: layer = 1; break;
        case MaterialKind::NightWood:
        case MaterialKind::Timber: layer = 2; break;
        case MaterialKind::WorkshopPlanks: layer = 3; break;
        case MaterialKind::LoadingSlab: layer = 4; break;
        case MaterialKind::Slate: layer = 5; break;
        case MaterialKind::Limestone:
        case MaterialKind::Sandstone: layer = 6; break;
        case MaterialKind::Steel: layer = 7; break;
        case MaterialKind::GardenPath: layer = 8; break;
        case MaterialKind::TealPanel: layer = 2; break;
        default: break;
        }
        glUniform1i(objectWoodLocation_, material == MaterialKind::NightWood);
        glUniform1i(finishLocation_, layer);
    }
    if (textured) {
        glActiveTexture(GL_TEXTURE5);
        const auto& surface = art_.material(material);
        glBindTexture(GL_TEXTURE_2D, surface.albedo);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, surface.normal);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(printedLocation_, material == MaterialKind::ExhibitLabel || material == MaterialKind::FreightLabel);
        const bool garden = material == MaterialKind::GardenPath;
        const bool paving = garden || material == MaterialKind::WorkshopPlanks || material == MaterialKind::LoadingSlab;
        glUniform1i(worldPavingLocation_, paving);
        glUniform1i(courtyardGroundLocation_, garden || material == MaterialKind::CourtyardGround);
        const bool masked = paving || material == MaterialKind::Porcelain || material == MaterialKind::Brass ||
                            material == MaterialKind::Marble || material == MaterialKind::GalleryTile ||
                            material == MaterialKind::GalleryAshlar ||
                            material == MaterialKind::CourtyardGround;
        glUniform1i(roughnessMaskLocation_, masked && roughnessMasks_ && !roughnessOverride_);
        glUniform4f(surfaceLocation_, roughnessOverride_ ? 0.72f : surface.roughness, surface.metalness,
                    surface.tileScale, normalMaps_ ? surface.relief : 0.0f);
    }
    const bool glaze = look_ && mesh == MeshKind::Vase && material == MaterialKind::Porcelain;
    if (glaze) glUniform1i(displayFinishLocation_, 3);
    setPose(transform, boxUniforms_, pitch);
    if (mesh == MeshKind::Box) {
        glBindVertexArray(vertexArray_);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_SHORT, nullptr);
    } else {
        glVertexAttrib3f(1, 1.0f, 1.0f, 1.0f);
        art_.drawMesh(mesh);
    }
    if (glaze) glUniform1i(displayFinishLocation_, 0);
}

void Renderer::drawSceneBox(const SceneBox& box) const {
    const auto& pose = box.transform;
    if (look_) {
        if (box.id == ObjectId::DisplayBase) {
            // Stack the stone and brass inside the existing collision footprint.
            const auto layer = [&](float bottom, float top, float scale, MaterialKind material) {
                auto part = pose;
                part.center.y += (bottom + top - 1.f) * pose.halfSize.y;
                part.halfSize = {pose.halfSize.x * scale, (top - bottom) * pose.halfSize.y,
                                 pose.halfSize.z * scale};
                const bool stone = material == MaterialKind::Marble;
                glUniform1i(displayFinishLocation_, stone ? 1 : 2);
                // The rectangular glass corners must sit on the full top slab.
                drawSurface(part, top == 1.f ? MeshKind::Box : MeshKind::Bevel, material, 1.f, 0.f,
                            stone ? Vec3{.83f,.94f,.98f} : Vec3{1,.92f,.72f});
            };
            layer(0, .14f, 1, MaterialKind::Marble);
            layer(.14f, .20f, .96f, MaterialKind::Brass);
            layer(.20f, .80f, .92f, MaterialKind::Marble);
            layer(.80f, .86f, .98f, MaterialKind::Brass);
            layer(.86f, 1, 1, MaterialKind::Marble);
            // The brass cradle belongs to the pedestal, even after pickup.
            glUniform1i(displayFinishLocation_, 2);
            drawSurface({{pose.center.x, pose.center.y + pose.halfSize.y + .035f, pose.center.z},
                         {.31f,.035f,.29f}, pose.yaw}, MeshKind::Plinth, MaterialKind::Brass);
            glUniform1i(displayFinishLocation_, 0);
            return;
        }
        const auto& colors = look_->palette;
        const auto draw = [&](MaterialKind material, Vec3 tint, MeshKind mesh = MeshKind::Box) {
            drawSurface(pose, mesh, material, box.brightness, 0, tint);
        };
        switch (box.lookSurface) {
        case LookSurface::Floor: draw(MaterialKind::NightTile, colors[1]); return;
        case LookSurface::Wall: draw(MaterialKind::NightPanel, colors[0]); return;
        case LookSurface::Roof: draw(MaterialKind::NightPanel, colors[3]); return;
        case LookSurface::Wood: draw(MaterialKind::NightWood, colors[2], MeshKind::Bevel); return;
        case LookSurface::Hedge: draw(MaterialKind::NightPanel, colors[3], MeshKind::Bevel); return;
        case LookSurface::Trim: draw(MaterialKind::NightPanel, colors[2], MeshKind::Bevel); return;
        case LookSurface::Lantern: {
            setVector(emissionLocation_, {0.83f, 0.225f, 0.031f});
            draw(MaterialKind::Amber, {1, 1, 1}, MeshKind::Lantern);
            setVector(emissionLocation_, {});
            return;
        }
        case LookSurface::Control:
            draw(MaterialKind::NightPanel, {0.59f, 0.33f, 0.055f}, MeshKind::Bevel);
            return;
        case LookSurface::Stripe: {
            setVector(emissionLocation_, {0.16f, 0.088f, 0.012f});
            draw(MaterialKind::NightPanel, {0.64f, 0.45f, 0.12f});
            setVector(emissionLocation_, {});
            return;
        }
        case LookSurface::RegionalMaterial:
            draw(box.material, {1, 1, 1}, box.mesh);
            return;
        case LookSurface::Default:
            if (box.opacity < 1.0f) {
                draw(MaterialKind::Glass, {1, 1, 1}, box.mesh);
                return;
            }
            break;
        }
    }
    if (!museumArt_ || (box.mesh == MeshKind::Box && box.material == MaterialKind::Graybox)) {
        drawBox(pose.center, pose.halfSize, pose.yaw, box.brightness);
        return;
    }
    const bool window = box.material == MaterialKind::Amber;
    if (window) setVector(emissionLocation_, {0.41f, 0.165f, 0.036f});
    drawSurface(pose, box.mesh, box.material, box.brightness);
    if (window) setVector(emissionLocation_, {});
    const auto detail = [&](Vec3 position, Vec3 halfSize, MaterialKind material) {
        const float c = std::cos(pose.yaw);
        const float s = std::sin(pose.yaw);
        const Vec3 center{pose.center.x + c * position.x + s * position.z, pose.center.y + position.y,
                          pose.center.z - s * position.x + c * position.z};
        drawSurface({center, halfSize, pose.yaw}, MeshKind::Box, material);
    };
    if (box.mesh == MeshKind::Crate) {
        const Vec3 size = pose.halfSize;
        // Recess the panels behind the stiles. Handles have a visible opening on both ends.
        for (float side : {-1.0f, 1.0f}) {
            for (int plank = 0; plank < 4; ++plank) {
                const float y = (plank - 1.5f) * size.y * 0.43f;
                detail({0, y, side * size.z * 0.947f}, {size.x * 0.82f, size.y * 0.20f, 0.021f}, MaterialKind::Timber);
            }
            for (float edge : {-1.0f, 1.0f}) {
                detail({edge * size.x * 0.82f, 0, side * size.z * 0.94f},
                       {size.x * 0.082f, size.y * 0.96f, 0.043f}, MaterialKind::Timber);
                detail({side * size.x * 0.97f, size.y * 0.20f, edge * size.z * 0.26f},
                       {0.044f, 0.055f, 0.044f}, MaterialKind::Brass);
            }
            detail({side * (size.x * 0.97f + 0.066f), size.y * 0.20f, 0},
                   {0.026f, 0.034f, size.z * 0.29f}, MaterialKind::Brass);
            detail({0, side * size.y * 0.90f, 0}, {size.x * 0.98f, size.y * 0.065f, size.z * 0.99f},
                   MaterialKind::Leather);
        }
    }
    if (box.id == static_cast<ObjectId>(54) && box.mesh == MeshKind::Crate) {
        // Side stencil faces the workshop overlook; the second faces the drag lane.
        const auto size = pose.halfSize;
        for (float angle : {0.0f, 1.5707963f}) {
            const float distance = angle == 0.0f ? size.z : size.x;
            const float yaw = pose.yaw + angle;
            Vec3 center{pose.center.x + std::sin(yaw) * (distance + 0.018f),
                        pose.center.y + 0.34f, pose.center.z + std::cos(yaw) * (distance + 0.018f)};
            drawSurface({center, {0.25f,0.16f,0.012f}, yaw}, MeshKind::Box, MaterialKind::FreightLabel);
        }
    }
    if (box.material == MaterialKind::Plaster && box.opacity >= 1.0f && pose.halfSize.y > 0.75f) {
        detail({0, -pose.halfSize.y + 0.11f, 0}, {pose.halfSize.x + 0.016f, 0.11f, pose.halfSize.z + 0.016f},
               MaterialKind::Limestone);
    }
}

void Renderer::drawOptic(const SceneLight& light, bool handheld) const {
    const Vec3 d = light.direction;
    const float yaw = std::atan2(d.x, d.z);
    const float pitch = std::atan2(-d.y, std::hypot(d.x,d.z));
    const auto behindLens = [&](float distance) {
        return Vec3{light.position.x - d.x * distance, light.position.y - d.y * distance,
                    light.position.z - d.z * distance};
    };
    const float radius = handheld ? 0.069f : 0.155f;
    const float halfLength = handheld ? 0.15f : 0.165f;
    drawSurface({behindLens(halfLength), {radius,radius,halfLength},yaw},
                MeshKind::OpticHousing, MaterialKind::Steel, 1.0f, pitch);
    if (handheld) {
        drawSurface({behindLens(0.20f), {0.071f,0.066f,0.065f},yaw},
                    MeshKind::Bevel, MaterialKind::Leather, 1.0f, pitch);
    }
    if (light.enabled)
        setVector(emissionLocation_, handheld ? Vec3{1.1f,0.95f,0.65f} : Vec3{2.1f,0.035f,0.014f});
    drawSurface({behindLens(0.006f),{radius*0.76f,radius*0.76f,0.012f},yaw},
                MeshKind::OpticLens, MaterialKind::Glass, 1.0f, pitch);
    setVector(emissionLocation_, {});
}

void Renderer::drawCharacter(Vec3 feet, float yaw, float height, CharacterPose pose, bool guard) const {
    if (look_) {
        for (const auto& part : styledParts(feet,yaw,height,pose,guard)) {
            const auto t = part.tint;
            // Warm the uniform in cool shadow without tinting the shared gameplay lights.
            const Vec3 bounce = guard ? Vec3{.0928f,.0696f,.0319f} : Vec3{.099f,.099f,.099f};
            setVector(actorRimLocation_, {bounce.x*t.x,bounce.y*t.y,bounce.z*t.z});
            setVector(emissionLocation_, part.glow);
            drawSurface(part.transform,part.mesh,part.material,1,part.pitch,t);
        }
        setVector(actorRimLocation_, {});
        setVector(emissionLocation_, {});
        return;
    }
    for (const auto& part : characterParts(feet, yaw, height, pose, guard)) {
        drawSurface(part.transform, part.mesh, part.material, 1.0f, part.pitch);
    }
}

void Renderer::verifyDepth(int width, int height) const {
    // The rear face is submitted last. Without depth testing, it overwrites this pixel.
    expectPixelColor(0, 0, background, "Framebuffer smoke test failed: expected the background color");
    expectPixelColor(width / 2, height / 2, front, "Depth smoke test failed: expected the front face");
}

void Renderer::drawOpaqueScene(const SceneSnapshot& scene, float eyeHeight) const {
    drawOpaqueBoxes(scene.boxes, eyeHeight);
}

bool Renderer::intersectsCamera(const Transform& bounds, const CameraView& view, float aspect) {
    const Vec3 offset{bounds.center.x - view.eye.x, bounds.center.y - view.eye.y, bounds.center.z - view.eye.z};
    const float c = std::cos(bounds.yaw), s = std::sin(bounds.yaw);
    const auto extent = [&](Vec3 axis) {
        return std::abs(c*axis.x-s*axis.z) * bounds.halfSize.x + std::abs(axis.y) * bounds.halfSize.y +
               std::abs(s*axis.x+c*axis.z) * bounds.halfSize.z;
    };
    const float depth = dot(offset, view.forward);
    const float depthExtent = extent(view.forward);
    if (depth - depthExtent > cameraFar || depth + depthExtent < cameraNear) return false;
    const auto sideVisible = [&](Vec3 direction, float tangent) {
        for (float sign : {-1.0f, 1.0f}) {
            const Vec3 plane{tangent * view.forward.x + sign * direction.x,
                             tangent * view.forward.y + sign * direction.y,
                             tangent * view.forward.z + sign * direction.z};
            if (dot(offset, plane) + extent(plane) < -.002f) return false;
        }
        return true;
    };
    return sideVisible(view.right, aspect / cameraFocal) && sideVisible(view.up, 1.0f / cameraFocal);
}

void Renderer::drawOpaqueBoxes(const SceneBoxes& boxes, float eyeHeight, bool frameDisplayCover) const {
    for (const SceneBox& box : boxes) {
        if (box.proxyOnly || box.decoration) continue;
        if (box.cutawayAbove && eyeHeight >= box.transform.center.y - box.transform.halfSize.y) continue;
        if (box.visualOnly && !museumArt_ && !(look_ && box.lookSurface == LookSurface::RegionalMaterial)) continue;
        if (box.opacity >= 1.0f) {
            drawSceneBox(box);
        } else if ((museumArt_ && box.material == MaterialKind::Glass && box.transform.halfSize.y > 0.30f) ||
                   (frameDisplayCover && box.id == ObjectId::DisplayGlass)) {
            const auto& pane = box.transform;
            const bool display = frameDisplayCover && box.id == ObjectId::DisplayGlass;
            if (display) {
                glUniform1i(displayFinishLocation_, 2);
                setVector(emissionLocation_, {.044f, .023f, .008f});
            }
            const float c = std::cos(pane.yaw);
            const float s = std::sin(pane.yaw);
            const auto frame = [&](Vec3 offset, Vec3 size) {
                const Vec3 center{pane.center.x + c * offset.x + s * offset.z, pane.center.y + offset.y,
                                  pane.center.z - s * offset.x + c * offset.z};
                drawSurface({center, size, pane.yaw}, MeshKind::Box, MaterialKind::Brass);
            };
            const Vec3 size = pane.halfSize;
            for (float side : {-1.0f, 1.0f}) {
                for (float edge : {-1.0f, 1.0f}) {
                    frame({side * size.x, 0, edge * size.z}, {0.017f, size.y, 0.017f});
                    frame({0, side * size.y, edge * size.z}, {size.x, 0.017f, 0.017f});
                    frame({edge * size.x, side * size.y, 0}, {0.017f, 0.017f, size.z});
                }
            }
            if (display) {
                glUniform1i(displayFinishLocation_, 0);
                setVector(emissionLocation_, {});
            }
        }
    }
}

bool Renderer::decorVisible(const SceneBox& box, const CameraView& view, float aspect) const {
    if (!look_ || box.decoration->batch > decorationBatch_ ||
        (box.cutawayAbove && view.eye.y >= box.transform.center.y-box.transform.halfSize.y)) return false;
    const auto& p=box.transform.center;
    const Vec3 offset{p.x-view.eye.x,p.y-view.eye.y,p.z-view.eye.z};
    const float limit=box.decoration->maxDistance;
    return dot(offset,offset)<=limit*limit && intersectsCamera(box.transform,view,aspect);
}

void Renderer::drawDecorations(const SceneBoxes& boxes, const CameraView& view, float aspect) const {
    if (!look_ || decorationBatch_ == 0) return;
    std::map<std::pair<std::string, int>, std::vector<ArtAssets::Instance>> groups;
    for (const auto& box : boxes) {
        if (!box.decoration || box.opacity < 1.0f || !decorVisible(box,view,aspect)) continue;
        const auto& p=box.transform;
        const auto& d=*box.decoration;
        const auto mesh = d.fountainWater ? "fountain-basin" : d.mesh;
        groups[{mesh, d.emissiveSwatch}].push_back({p.center,p.halfSize,
            {std::cos(p.yaw),std::sin(p.yaw),(d.palette+.5f)/8,
             d.swatch < 0 ? -1.0f : (d.swatch+.5f)/32}});
    }
    // Seed small clusters around the authored planting sites, without adding scene boxes.
    // Cull using an expanded bound, then taper the height before the last visible metre.
    if (pbrEnabled_ && decorationBatch_ >= 1) {
        for (const auto& box : boxes) {
            if (!box.decoration || box.decoration->mesh != "grass-tuft") continue;
            const auto& p = box.transform.center;
            const Vec3 delta{p.x-view.eye.x,p.y-view.eye.y,p.z-view.eye.z};
            if (dot(delta,delta) > 15*15 || !intersectsCamera({p,{2,.22f,2},0},view,aspect)) continue;
            auto& grass = groups[{"grass-tuft",-1}];
            for (int i = 1; i <= 76; ++i) {
                const float angle = i * 2.399963f + p.x;
                const float radius = std::sqrt(i / 76.f);
                const float x = p.x + 1.62f * radius * std::cos(angle);
                const float n = -p.z + .86f * radius * std::sin(angle);
                if (x < -31.8f || n < .19f || n > 24.8f || x > 11.7f ||
                    (n < 11 && (n > 6.82f || (n > 2.05f && n < 5.87f))) ||
                    (n > 11 && x > 7.92f && n < 19.6f) ||
                    (x+24.1f)*(x+24.1f)+(n-1.4f)*(n-1.4f)<2.15f) continue;
                const Vec3 offset{x-view.eye.x,-view.eye.y,-n-view.eye.z};
                const float fade = std::min(1.f, (13.f - std::sqrt(dot(offset,offset))) / 3.f);
                if (fade <= .05f) continue;
                const float h = (.052f + .019f * std::sin(angle*7)) * fade;
                const float w = .19f + .054f * std::cos(angle*13);
                grass.push_back({{x,h-.002f,-n},{w,h,w*.8f},{std::cos(angle),std::sin(angle),
                                 (box.decoration->palette+.5f)/8,(12.5f+i%3)/32}});
            }
        }
    }
    if (groups.empty()) return;
    glUniform1i(decoratingLocation_,GL_TRUE);
    glUniform1i(fountainWaterLocation_, GL_FALSE);
    glUniform1i(useMaterialLocation_,GL_TRUE);
    glUniform2f(boxUniforms_.pitch,1,0);
    glUniform4f(surfaceLocation_,.82f,0,1,0);
    setVector(lookTintLocation_,{1,1,1});
    glActiveTexture(GL_TEXTURE9);
    glBindTexture(GL_TEXTURE_2D,art_.decorationPalette());
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_CULL_FACE);
    std::vector<ArtAssets::Instance> single(1);
    for (const auto& [key, instances] : groups) {
        const auto& [name, emissiveSwatch] = key;
        int layer = -1;
        if (pbrEnabled_) {
            if (name == "grass-tuft") layer = 14; // vertex wind only
            else if (name == "moon-portal" || name == "fountain-basin") layer = 6;
            else if (name == "trim-a" || name == "trim-b") layer = 13;
            else if (name == "trim-i" || name == "cart") layer = 7;
            else if (name == "gallery-trim" || name.rfind("trim-",0) == 0 || name == "bevel") layer = 15;
        }
        glUniform1i(finishLocation_, layer);
        if (name.rfind("tree-",0)==0) glUniform2f(plantLocation_,.12f,1.53f);
        else if (name=="hedge" || name.rfind("plant-bush-",0)==0) glUniform2f(plantLocation_,.047f,2.47f);
        else if (name=="grass-tuft") glUniform2f(plantLocation_,.024f,3.84f);
        else glUniform2f(plantLocation_,0,0);
        glUniform1i(decorEmissionSwatchLocation_, emissiveSwatch);
        if (name == "lamp-wall" && wallLamp_) setVector(emissionLocation_, {1.65f,.54f,.09f});
        if (decorationInstancing_) art_.drawDecoration(name, instances);
        else for (const auto& instance : instances) {
            single.front() = instance;
            art_.drawDecoration(name, single);
        }
        if (name == "lamp-wall") setVector(emissionLocation_, {});
    }
    glUniform2f(plantLocation_,0,0);
    glUniform1i(finishLocation_, -1);
    glDisable(GL_CULL_FACE);
    glUniform1i(decoratingLocation_,GL_FALSE);
}

void Renderer::drawEnvironment(const SceneOverlay& overlay, const CameraView& view, float aspect,
                               const SceneBoxes& surfaces, const SceneLight* moon, int moonSlot,
                               const ShadowMatrices& matrices) const {
    const auto& fx = overlay.environment;
    const auto* events = overlay.environmentEvents;
    const bool dragging = fx.dragDust && events && !events->puffs().empty();
    if (!fx.moths && !fx.fireflies && !fx.leaves && !fx.dust && !fx.fountain && !dragging &&
        !fx.moonDust && !overlay.exhibitCenter) return;
    enum Kind { Moth, Firefly, Dust, Leaf, Mist, Drop, Ripple, DragDust, MoonDust, Exhibit };
    bool started = false;
    const auto emit = [&](Kind kind, Vec3 p, int count, float radius, float parameter = 0.f) {
        const float dx = p.x-view.eye.x, dz = p.z-view.eye.z;
        if (dx*dx+dz*dz > 24*24 || !intersectsCamera({p,{radius,radius,radius}},view,aspect)) return;
        if (!started) {
            // Detach before sampling. Soft particles compare against opaque depth without writing it.
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,0,0);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D,postProcess_.sceneDepth());
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glDisable(GL_CULL_FACE);
            glBindVertexArray(vertexArray_);
            environmentShader_.bind();
            glUniform1i(envDepth_,0);
            glUniform1i(envShadow_,1);
            if (fx.moonDust && moon) {
                shadowPass_.bindDepthTexture(1);
                glActiveTexture(GL_TEXTURE0);
                glUniformMatrix4fv(envMoonMatrix_,1,GL_FALSE,matrices[moonSlot].data());
                glUniform1i(envMoonSlot_,moonSlot);
                setVector(envMoonRay_,moon->direction);
            }
            glUniform2f(envClip_,cameraNear,cameraFar);
            const auto matrix = viewProjection(view,aspect,cameraFocal,cameraNear,cameraFar);
            glUniformMatrix4fv(envMatrix_,1,GL_FALSE,matrix.data());
            setVector(envRight_,view.right);
            setVector(envUp_,view.up);
            glUniform1f(envClock_,overlay.waterTime);
            glUniform1i(envWind_,fx.wind);
            started = true;
        }
        glUniform4f(envOrigin_,p.x,p.y,p.z,parameter);
        glUniform1i(envKind_,kind);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,count);
    };
    if (fx.moonDust && moon) {
        // Apertures C-South and W3, from level-v2-play.js. Use their interior faces.
        emit(MoonDust,{16,2.345f,-11.06f},180,5,0);
        emit(MoonDust,{12.06f,2.295f,-32},200,7,1);
    }
    if (dragging) {
        for (const auto& puff : events->puffs())
            emit(DragDust,puff.position,4,.45f,puff.age/.52f);
    }
    for (const auto& light : *overlay.environmentLights) {
        if (light.broken && light.breakableFixture && fx.moths && fx.scatter &&
            events && events->startled()==light.breakableFixture)
            emit(Moth,light.position,3,2.2f,events->flightAge());
        if (!light.enabled || light.broken || light.directional) continue;
        const bool lantern = light.id>=312 && light.id<=315;
        if (fx.moths && (lantern || light.breakableFixture)) emit(Moth,light.position,3,1);
        if (fx.dust && (!light.wallLamp || wallLamp_)) {
            const auto& p = light.position;
            emit(Dust,{p.x,p.y*.56f,p.z+(lantern ? .85f : 0.f)},
                 light.wallLamp ? 18 : lantern ? 44 : 84,2.6f,light.wallLamp ? 1.f : 0.f);
        }
    }
    if (fx.fireflies) {
        emit(Firefly,{4.4f,1.18f,-18.8f},9,2.6f);
        emit(Firefly,{6.65f,1,-22.6f},7,2.6f);
    }
    if (fx.leaves) {
        for (float x : {-28.f,-21.f,-14.f,-6.f})
            emit(Leaf,{x,1.6f,-4.3f},5,3.5f);
        emit(Leaf,{3.1f,1.6f,-19.5f},4,3.5f);
    }
    if (fx.fountain) {
        for (const auto& box : surfaces) {
            if (!box.decoration || !box.decoration->fountainWater) continue;
            const auto& pose = box.transform;
            for (Kind kind : {Mist,Drop,Ripple})
                emit(kind,pose.center,kind==Mist ? 28 : kind==Drop ? 56 : 14,1.2f,pose.yaw);
        }
    }
    if (overlay.exhibitCenter)
        emit(Exhibit,*overlay.exhibitCenter,14,.78f,overlay.glowPhase);
    if (started) {
        if (fx.moonDust && moon) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D_ARRAY,0);
            glActiveTexture(GL_TEXTURE0);
        }
        glDisable(GL_BLEND);
        glBindTexture(GL_TEXTURE_2D,0);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,postProcess_.sceneDepth(),0);
    }
}

void Renderer::drawFountainWater(const SceneBoxes& boxes, const CameraView& view, float aspect, float waterTime) const {
    if (!look_ || decorationBatch_ == 0) return;
    std::vector<ArtAssets::Instance> water;
    for (const auto& box : boxes) {
        if (!box.decoration || !box.decoration->fountainWater || !decorVisible(box, view, aspect)) continue;
        const auto& pose = box.transform;
        water.push_back({pose.center, pose.halfSize, {std::cos(pose.yaw), std::sin(pose.yaw), 0, -1}});
    }
    if (water.empty()) return;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glUniform1i(finishLocation_, -1);
    glUniform1i(decoratingLocation_, GL_TRUE);
    glUniform1i(fountainWaterLocation_, GL_TRUE);
    glUniform1i(decorEmissionSwatchLocation_, -1);
    glUniform1i(useMaterialLocation_, GL_TRUE);
    glUniform2f(boxUniforms_.pitch, 1, 0);
    glUniform4f(surfaceLocation_, .16f, 0, 1, 0);
    glUniform1f(waterTimeLocation_, waterTime);
    setVector(lookTintLocation_, {1, 1, 1});
    if (decorationInstancing_) art_.drawDecoration("fountain-water", water);
    else for (const auto& instance : water) art_.drawDecoration("fountain-water", {instance});
    glUniform1i(fountainWaterLocation_, GL_FALSE);
    glUniform1i(decoratingLocation_, GL_FALSE);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

void Renderer::drawParticles(const std::vector<EventParticle>& particles, const CameraView& view) const {
    if (particles.empty()) return;
    std::vector<const EventParticle*> sorted;
    sorted.reserve(particles.size());
    for (const auto& p : particles) sorted.push_back(&p);
    const auto depth = [&](const EventParticle* p) {
        const auto& c = p->body.center;
        return (c.x - view.eye.x) * view.forward.x + (c.y - view.eye.y) * view.forward.y +
               (c.z - view.eye.z) * view.forward.z;
    };
    std::sort(sorted.begin(), sorted.end(), [&](const EventParticle* a, const EventParticle* b) {
        return depth(a) > depth(b);
    });
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glUniform1i(useLightingLocation_, GL_FALSE);
    glUniform1i(useMaterialLocation_, GL_FALSE);
    glUniform1f(brightnessLocation_, 0.0f);
    for (const auto* p : sorted) {
        const float remaining = p->life / p->duration;
        Vec3 color;
        float alpha;
        MeshKind mesh = MeshKind::GlassShard;
        switch (p->kind) {
        case ParticleKind::Glass: {
            const float glint = 0.42f + 0.58f * std::abs(std::sin(p->pitch + p->body.yaw));
            color = {0.11f * glint, 0.77f * glint, 1.18f * glint};
            alpha = 0.75f * std::min(1.0f, remaining * 2.4f);
            break;
        }
        case ParticleKind::Spark:
            color = {3.8f, 0.52f + 1.5f * remaining, 0.14f};
            alpha = remaining;
            break;
        case ParticleKind::Dust:
            color = {0.42f, 0.33f, 0.22f};
            alpha = 0.32f * remaining;
            break;
        case ParticleKind::Ring:
            mesh = MeshKind::ImpactRing;
            color = {1.8f, 1.0f, 0.30f};
            alpha = 0.68f * remaining * remaining;
            break;
        case ParticleKind::Flash:
            color = {5.4f, 3.5f, 1.0f};
            alpha = 0.95f * remaining;
            break;
        }
        glUniform1f(opacityLocation_, alpha);
        setVector(emissionLocation_, color);
        setPose(p->body, boxUniforms_, mesh == MeshKind::ImpactRing ? 0.0f : p->pitch);
        art_.drawMesh(mesh);
    }
    setVector(emissionLocation_, {});
    glUniform1f(opacityLocation_, 1.0f);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Renderer::drawGlass(const SceneBoxes& boxes, const CameraView& view, float aspect) const {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    for (const SceneBox& box : boxes) {
        if (box.cutawayAbove && view.eye.y >= box.transform.center.y - box.transform.halfSize.y) continue;
        if (box.decoration && !decorVisible(box,view,aspect)) continue;
        if (box.opacity < 1.0f) {
            glUniform1f(opacityLocation_, box.opacity);
            drawSceneBox(box);
        }
    }
    glUniform1f(opacityLocation_, 1.0f);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

ShadowMatrices Renderer::updateShadows(const SceneSnapshot& scene, const Transform* players, int count,
                                       bool showDepth) {
    ShadowMatrices matrices{};
    std::array<bool, maxSceneLights> redraw{};
    std::vector<Transform> casters;
    casters.reserve(scene.boxes.size() + count);
    shadowStats_ = {};
    const int primarySlot = scene.primarySlot();
    for (int i = 0; i < maxSceneLights; ++i) {
        const auto& light = scene.lights[i];
        auto& cache = shadowCache_[i];
        if (!light.enabled || light.intensity <= 0.0f) {
            cache.valid = false;
            cache.casters.clear();
            redraw[i] = i == primarySlot && showDepth;
            continue;
        }

        const bool monitor = i >= maxExposureLights;
        matrices[i] = lightProjection(light, monitor);
        const auto mask = monitor ? CollisionMask::Sight : CollisionMask::Light;
        casters.clear();
        for (const SceneBox& box : scene.boxes) {
            if (box.id != light.source && matchesMask(box.collision, mask) &&
                intersectsShadowVolume(matrices[i], box.transform)) {
                casters.push_back(box.transform);
            }
        }
        // V2 probes, like CPU rays, sample only the environment. Actors join
        // these same layers once the probe draw has been submitted.
        for (int j = 0; !scene.look && j < count; ++j) {
            if (intersectsShadowVolume(matrices[i], players[j])) casters.push_back(players[j]);
        }
        if (shadowCaching_ && cache.valid && shadowGeneration_ == scene.generation && cache.lightId == light.id &&
            cache.matrix == matrices[i] &&
            std::equal(casters.begin(), casters.end(), cache.casters.begin(), cache.casters.end(), sameTransform)) {
            ++shadowStats_.reused;
            continue;
        }
        cache.valid = true;
        cache.lightId = light.id;
        cache.matrix = matrices[i];
        cache.casters.swap(casters);
        redraw[i] = true;
        ++shadowStats_.updated;
    }
    shadowGeneration_ = scene.generation;

    for (int i = 0; i < maxSceneLights; ++i) {
        if (!redraw[i]) continue;
        shadowPass_.begin(i);
        depthShader_.bind();
        glUniformMatrix4fv(depthViewProjectionLocation_, 1, GL_FALSE, matrices[i].data());
        glBindVertexArray(vertexArray_);
        for (const auto& caster : shadowCache_[i].casters) {
            drawGeometry(caster, depthBoxUniforms_);
        }
        shadowPass_.end();
    }
    return matrices;
}

void Renderer::appendActorShadows(const SceneSnapshot& scene, const ShadowMatrices& matrices, const Transform& player,
                                   const std::vector<GuardAI>& guards, const SceneOverlay& overlay) {
    depthShader_.bind();
    const auto cast = [&](Vec3 feet, float yaw, float height, CharacterPose pose, std::uint32_t owner) {
        // Conservative envelope includes outstretched arms, boots and scarf.
        const Transform bounds{{feet.x, feet.y+height*.5f, feet.z}, {1.55f, height*.65f, 1.55f}};
        std::vector<CharacterPart> parts;
        for (int i = 0; i < maxSceneLights; ++i) {
            const auto& light = scene.lights[i];
            if (!light.enabled || light.intensity <= 0 || (owner && light.id == owner) ||
                !intersectsShadowVolume(matrices[i], bounds)) continue;
            if (parts.empty()) parts = styledParts(feet, yaw, height, pose, owner != 0);
            shadowPass_.begin(i, false);
            glUniformMatrix4fv(depthViewProjectionLocation_, 1, GL_FALSE, matrices[i].data());
            for (const auto& part : parts) {
                setPose(part.transform, depthBoxUniforms_, part.pitch);
                art_.drawMesh(part.mesh);
            }
            shadowPass_.end();
            // Never reuse a pose as static geometry, even if the actor has
            // since left the light volume or only moved an arm in place.
            shadowCache_[i].valid = false;
        }
    };
    cast({player.center.x, player.center.y-player.halfSize.y, player.center.z},
         player.yaw, 1.4f, overlay.playerPose, 0);
    for (std::size_t i = 0; i < guards.size(); ++i) {
        const auto& guard = guards[i];
        cast(guard.position(), guard.yaw(), 1.72f,
             i < overlay.guardPoses.size() ? overlay.guardPoses[i] : CharacterPose{}, guard.id());
    }
}

#ifdef UMBRA_TEST_BUILD
void Renderer::renderMoonCasters(const SceneSnapshot& scene, const ShadowMatrix& matrix, const Transform& player,
                                 const std::vector<GuardAI>& guards, const SceneOverlay& overlay) {
    artMoonShadow_.begin(0);
    depthShader_.bind();
    glUniformMatrix4fv(depthViewProjectionLocation_, 1, GL_FALSE, matrix.data());
    const auto cast = [&](const Transform& transform, MeshKind mesh, float pitch) {
        if (mesh == MeshKind::Box) {
            drawGeometry(transform, depthBoxUniforms_);
        } else {
            setPose(transform, depthBoxUniforms_, pitch);
            art_.drawMesh(mesh);
        }
    };
    for (const auto& box : scene.boxes) {
        if (matchesMask(box.collision, CollisionMask::Light) && intersectsShadowVolume(matrix, box.transform))
            cast(box.transform, box.mesh, 0.0f);
    }
    const auto actor = [&](Vec3 feet, float yaw, float height, CharacterPose pose, bool guard) {
        if (look_) {
            for (const auto& part : styledParts(feet,yaw,height,pose,guard))
                cast(part.transform,part.mesh,part.pitch);
            return;
        }
        for (const auto& part : characterParts(feet, yaw, height, pose, guard))
            cast(part.transform, part.mesh, part.pitch);
    };
    actor({player.center.x, player.center.y - player.halfSize.y, player.center.z},
          player.yaw, 1.40f, overlay.playerPose, false);
    for (std::size_t i = 0; i < guards.size(); ++i)
        actor(guards[i].position(), guards[i].yaw(), 1.72f,
              i < overlay.guardPoses.size() ? overlay.guardPoses[i] : CharacterPose{}, true);
    artMoonShadow_.end();
}
#endif
bool Renderer::submitLightProbes(const SceneSnapshot& scene, const ShadowMatrices& matrices,
                                 const Transform* players, int count) {
    shadowPass_.bindDepthTexture();
    glBindVertexArray(vertexArray_);
    return lightProbePass_.submit(scene, matrices, players, count);
}

bool Renderer::captureLightProbes(const SceneSnapshot& scene, const Transform* players, int count) {
    if (count < 1 || count > maxProbeGroups) {
        throw std::invalid_argument("Invalid light probe group count");
    }
    shadowPass_.beginTiming();
    const auto matrices = updateShadows(scene, players, count);
    shadowPass_.endTiming();
    return submitLightProbes(scene, matrices, players, count);
}

std::optional<LightProbeResult> Renderer::pollLightProbes(const SceneSnapshot& scene) {
    return lightProbePass_.poll(scene.generation, scene.frame);
}

void Renderer::drawMissionVase(int width, int height, int x, int y, int size, float angle, float opacity) {
    glViewport(x, height-y-size, size, size);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendColor(0,0,0,opacity);
    glBlendFunc(GL_CONSTANT_ALPHA,GL_ONE_MINUS_CONSTANT_ALPHA);
    vaseShader_.bind();
    glUniform1f(vaseShader_.uniformLocation("angle"), angle);
    art_.drawMesh(MeshKind::Vase);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, width, height);
}

void Renderer::drawLitScene(int width, int height, const CameraView& view, const SceneSnapshot& scene,
                            const Transform& player, bool showDepth,
                            const std::vector<GuardAI>& guards, std::optional<DecoyPose> decoy,
                            const std::optional<Transform>& exhibit, const std::optional<Transform>& exit,
                            const SceneOverlay& overlay, const SceneBoxes* cameraBoxes) {
    const int primarySlot = scene.primarySlot();
    const auto moon = std::find_if(scene.lights.begin(), scene.lights.end(),
        [](const SceneLight& light) { return light.directional; });
    const int moonSlot = static_cast<int>(moon - scene.lights.begin());
    const SceneLight& light = scene.lights[primarySlot];
    const SceneBoxes& surfaces = cameraBoxes ? *cameraBoxes : scene.boxes;
    shadowPass_.beginTiming();
    const auto matrices = updateShadows(scene, &player, 1, showDepth);
    // Sample world occlusion before adding actors, so a hood cannot hide its own probes.
    if (!overlay.presentation) submitLightProbes(scene, matrices, &player, 1);
    if (scene.look) appendActorShadows(scene, matrices, player, guards, overlay);
    shadowPass_.endTiming();
    look_ = nightLookEnabled_ && postProcessing_ && !showDepth ? scene.look : std::nullopt;
    if (showDepth) {
        glDisable(GL_DEPTH_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        const int side = std::min(width, height);
        glViewport((width - side) / 2, (height - side) / 2, side, side);
        debugShader_.bind();
        glUniform2f(debugDepthRangeLocation_, spotlightNearPlane, light.range);
        glUniform1i(debugDepthLayerLocation_, primarySlot);
        shadowPass_.bindDepthTexture();
        glBindVertexArray(vertexArray_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        return;
    }

#ifdef UMBRA_TEST_BUILD
    const bool artMoon = museumArt_ && moon != scene.lights.end() && moon->enabled;
    if (artMoon) renderMoonCasters(scene, matrices[moonSlot], player, guards, overlay);
#else
    constexpr bool artMoon = false;
#endif
    auto visualLights = scene.lights;
    if (postProcessing_) {
        postProcess_.beginScene(width, height, {0.009f, 0.018f, 0.035f});
        prepareGeometry(width, height, view, true);
        for (auto& visual : visualLights) {
            // K masks only the frozen comparison. Probes always retain live light data.
            if (visual.wallLamp && !wallLamp_) visual.enabled = false;
            visual.intensity *= visual.visualIntensityScale;
        }
    } else {
        beginFrame(width, height, view);
    }
    glUniform1i(useLightingLocation_, geometryPreview_ ? GL_FALSE : GL_TRUE);
    if (look_) {
        glUniform1i(lookLocation_, GL_TRUE);
        setVector(lookTintLocation_, {1, 1, 1});
        glUniform4f(lookAmbientLocation_, look_->ambient.x, look_->ambient.y, look_->ambient.z, look_->ambientStrength);
        setVector(lookBounceLocation_, {look_->ambient.x * .44f + look_->ground.x * .65f,
                                      look_->ambient.y * .43f + look_->ground.y * .65f,
                                      look_->ambient.z * .52f + look_->ground.z * .65f});
        setVector(actorRimLocation_, {});
    }
    glUniform1i(artMoonLocation_, artMoon ? moonSlot : -1);
#ifdef UMBRA_TEST_BUILD
    if (artMoon) artMoonShadow_.bindDepthTexture(8);
#endif
    glActiveTexture(GL_TEXTURE0);
    if (look_ && reflections_) {
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_CUBE_MAP, art_.regionalEnvironment(look_->environment));
        const bool blend = look_->environment != look_->nextEnvironment && look_->environmentMix > 0;
        if (blend) {
            glActiveTexture(GL_TEXTURE11);
            glBindTexture(GL_TEXTURE_CUBE_MAP, art_.regionalEnvironment(look_->nextEnvironment));
        }
        glUniform1f(reflectionMixLocation_, blend ? look_->environmentMix : 0.f);
        glActiveTexture(GL_TEXTURE0);
    }
#ifdef UMBRA_TEST_BUILD
    else if (museumArt_ && reflections_) {
        const auto base = std::find_if(scene.boxes.begin(), scene.boxes.end(),
            [](const SceneBox& box) { return box.id == ObjectId::DisplayBase; });
        if (base != scene.boxes.end()) {
            const auto center = base->transform.center;
            glUniform4f(environmentLocation_, center.x, center.y, center.z, 1.0f);
            glActiveTexture(GL_TEXTURE7);
            glBindTexture(GL_TEXTURE_CUBE_MAP, art_.galleryEnvironment());
            glActiveTexture(GL_TEXTURE0);
        }
    }
#endif
    lightUniforms_.upload(visualLights, matrices);
    shadowPass_.bindDepthTexture();
    if (museumArt_ && wallLamp_ && scene.accent) {
        const auto& lamp = *scene.accent;
        glUniform4f(accentPosition_, lamp.position.x, lamp.position.y, lamp.position.z, lamp.range);
        setVector(accentRadiance_, lamp.radiance);
        glUniform4f(accentWall_, lamp.wallNormal.x, lamp.wallNormal.y, lamp.wallNormal.z, lamp.wallDistance);
    }
    if (look_ && pbrEnabled_) {
        glActiveTexture(GL_TEXTURE10);
        glBindTexture(GL_TEXTURE_2D_ARRAY, art_.surfaceLayers());
        glActiveTexture(GL_TEXTURE0);
        glUniform3f(finishOptionsLocation_, normalMaps_ ? 1.f : 0.f,
                    roughnessMasks_ ? 1.f : 0.f, roughnessOverride_ ? 1.f : 0.f);
    }
    glUniform1f(breezeLocation_, overlay.environment.wind ? overlay.waterTime : -1.f);
    drawOpaqueBoxes(surfaces, view.eye.y, overlay.frameDisplayCover);
    drawDecorations(surfaces,view,static_cast<float>(width)/height);
    for (const auto& regionalLamp : scene.lights) {
        if (!regionalLamp.breakableFixture) continue;
        const auto bulb = std::find_if(surfaces.begin(), surfaces.end(), [&](const SceneBox& box) {
            return box.id == regionalLamp.breakableFixture;
        });
        if (bulb == surfaces.end()) continue;
        if (regionalLamp.enabled) {
            const auto color = regionalLamp.color;
            setVector(emissionLocation_, {2.1f * color.x, 2.1f * color.y, 2.1f * color.z});
        }
        drawSurface(bulb->transform, regionalLamp.broken ? MeshKind::BrokenBulb : MeshKind::Opal,
                    regionalLamp.broken ? MaterialKind::Glass : MaterialKind::Porcelain);
        setVector(emissionLocation_, {});
    }
    for (const auto& emitter : overlay.monitorEmitters) drawOptic(emitter, false);
    // A retracted camera can sit inside the avatar's silhouette.
    constexpr float nearPlane = 0.10f;
    const float eyeRadius = std::hypot(view.eye.x - player.center.x, view.eye.z - player.center.z);
    const float playerRadius = std::hypot(player.halfSize.x, player.halfSize.z);
    if (!view.hidePlayer && (eyeRadius > playerRadius + nearPlane ||
        std::abs(view.eye.y - player.center.y) > player.halfSize.y + nearPlane)) {
        if (museumArt_ || look_) {
            if (look_) glUniform1i(useLightingLocation_, GL_TRUE);
            drawCharacter({player.center.x, player.center.y - player.halfSize.y, player.center.z},
                          player.yaw, 1.40f, overlay.playerPose, false);
        } else {
            drawBox(player.center, player.halfSize, player.yaw);
        }
    }
    if (postProcessing_ && (museumArt_ || (light.enabled && light.intensity > 0.0f))) {
        const auto source = std::find_if(scene.boxes.begin(), scene.boxes.end(),
            [&](const SceneBox& box) { return box.id == light.source; });
        if (source != scene.boxes.end()) {
            const Transform& housing = source->transform;
            const float offset = housing.halfSize.z + 0.015f;
            const Vec3 lens{housing.center.x + std::sin(housing.yaw) * offset,
                            housing.center.y - housing.halfSize.y * 0.18f,
                            housing.center.z + std::cos(housing.yaw) * offset};
            if (museumArt_ && scene.lampBroken) {
                drawSurface({lens, {housing.halfSize.x * 0.62f, housing.halfSize.y * 0.58f, 0.043f}, housing.yaw},
                            MeshKind::BrokenBulb, MaterialKind::Glass);
            } else if (museumArt_) {
                const float glow = light.enabled && light.intensity > 0.0f ? 2.4f : 0.0f;
                setVector(emissionLocation_, {glow, glow * 0.61f, glow * 0.23f});
                drawSurface(housing, MeshKind::Lantern, MaterialKind::Brass);
            } else {
                glUniform3f(emissionLocation_, light.color.x * 2.6f, light.color.y * 2.6f, light.color.z * 2.6f);
                drawBox(lens, {housing.halfSize.x * 0.72f, housing.halfSize.y * 0.38f, 0.023f}, housing.yaw);
            }
            glUniform3f(emissionLocation_, 0.0f, 0.0f, 0.0f);
        }
    }
    glUniform1i(useLightingLocation_, GL_FALSE);
    if (decoy) {
        glUniform1i(useLightingLocation_, GL_TRUE);
        const Transform bell{decoy->center, {0.13f, 0.13f, 0.13f}, decoy->yaw};
        drawSurface(bell, MeshKind::Bell, MaterialKind::SatinBrass, 1.0f, decoy->pitch);
        drawSurface(bell, MeshKind::BellRibbon, MaterialKind::Scarf, 1.0f, decoy->pitch);
        glUniform1i(useLightingLocation_, GL_FALSE);
    }
    const auto& pose = overlay.playerPose;
    if (look_ && !exhibit && pose.gesture == Gesture::Collect && !view.hidePlayer) {
        // Inventory changes on E. Only the visual copy travels into the player's hands.
        const float u = std::clamp((pose.progress-.16f)/.68f,0.f,1.f);
        const float t = u*u*(3-2*u);
        const float size = 1-t*t;
        if (size>.05f) {
            const Vec3 target{player.center.x+.36f*std::sin(pose.body),player.center.y+.13f,
                              player.center.z+.36f*std::cos(pose.body)};
            const auto a = pose.pickup;
            const Vec3 center{a.x+(target.x-a.x)*t,a.y+(target.y-a.y)*t+.17f*std::sin(3.14159f*t),
                              a.z+(target.z-a.z)*t};
            glUniform1i(useLightingLocation_,GL_TRUE);
            setVector(emissionLocation_,{.004f,.065f,.044f});
            drawSurface({center,{.25f*size,.30f*size,.25f*size}},MeshKind::Vase,MaterialKind::Porcelain);
            setVector(emissionLocation_,{});
            glUniform1i(useLightingLocation_,GL_FALSE);
        }
    }
    if (exhibit) {
        const auto p = exhibit->center;
        if (museumArt_ || look_) {
            glUniform1i(useLightingLocation_, GL_TRUE);
            const float surface = p.y + exhibit->halfSize.y;
            if (!look_) drawSurface({{p.x, surface + 0.035f, p.z}, {0.31f, 0.035f, 0.29f}}, MeshKind::Plinth, MaterialKind::Brass);
            setVector(emissionLocation_, {0.004f, 0.065f, 0.044f});
            drawSurface({{p.x, surface + 0.37f, p.z}, {0.25f, 0.30f, 0.25f}}, MeshKind::Vase, MaterialKind::Porcelain);
            setVector(emissionLocation_, {});
            glUniform1i(useLightingLocation_, GL_FALSE);
        } else {
            drawBox({p.x, p.y + exhibit->halfSize.y + 0.18f, p.z},
                    {0.18f, 0.18f, 0.18f}, 0.78f, 1.0f);
        }
    }
    if (exit) {
        auto marker = exit->center;
        marker.y -= exit->halfSize.y - 0.015f;
        const float yaw = exit->yaw;
        for (const float side : {-1.0f, 1.0f}) {
            const float offset = side * exit->halfSize.z;
            drawBox({marker.x + offset * std::sin(yaw), marker.y, marker.z + offset * std::cos(yaw)},
                    {exit->halfSize.x, 0.015f, 0.035f}, yaw);
        }
    }
    for (std::size_t i = 0; i < guards.size(); ++i) {
        const auto& guard = guards[i];
        if (guard.id() == overlay.viewingGuard) {
            continue;
        }
        const Vec3 feet = guard.position();
        const float yaw = guard.yaw();
        if (museumArt_ || look_) {
            glUniform1i(useLightingLocation_, GL_TRUE);
            const CharacterPose pose = i < overlay.guardPoses.size() ? overlay.guardPoses[i] : CharacterPose{};
            drawCharacter(feet, yaw, 1.72f, pose, true);
            if (const auto lamp = guard.flashlight(pose)) drawOptic(*lamp, true);
            glUniform1i(useLightingLocation_, GL_FALSE);
        } else {
            drawBox({feet.x, feet.y + 0.85f, feet.z}, {0.33f, 0.85f, 0.27f}, yaw, 0.80f);
            drawBox({feet.x + 0.36f * std::sin(yaw), feet.y + 1.12f, feet.z + 0.36f * std::cos(yaw)},
                    {0.10f, 0.08f, 0.13f}, yaw, guard.seesPlayer() ? 1.0f : 0.65f);
        }
    }
    if (postProcessing_) {
        postProcess_.composite(view, cameraFocal, cameraNear, cameraFar, postEffects_.ambientOcclusion,
                               museumArt_ && moon != scene.lights.end(), moon != scene.lights.end() ? moon->direction : Vec3{}, look_);
        if (look_ && outline_) postProcess_.outline(cameraNear, cameraFar);
        shadowPass_.bindDepthTexture();
    }
    bool lampBeam = false;
    for (int i = 0; i < maxExposureLights; ++i) {
        auto& beam = visualLights[i];
        const bool handLight = look_ && beam.handheld;
        beam.enabled = beam.enabled && !beam.directional && (beam.volumetric || i == primarySlot || handLight);
        if (look_ && beam.enabled && beam.color.x > beam.color.z) beam.color = {1, .69f, .36f};
        lampBeam = lampBeam || (beam.enabled && beam.intensity > 0.0f);
    }
    const bool monitorBeam = std::any_of(scene.lights.begin() + maxExposureLights, scene.lights.end(),
                                        [](const SceneLight& monitor) { return monitor.enabled; });
    if (volumetricLighting_ && (lampBeam || monitorBeam)) {
        volumetricPass_.draw(width, height, view, visualLights, matrices, cameraFocal, cameraNear, cameraFar,
                             postProcessing_ ? postProcess_.sceneDepth() : 0,
                             look_ ? 0.028f : museumArt_ && postProcessing_ ? 0.21f : postProcessing_ ? 0.26f : 1.0f,
                             look_.has_value());
        shader_.bind();
    }
    if (postProcessing_) {
        postProcess_.beginTransparency();
        shader_.bind();
        glUniform1i(separateAmbientLocation_, GL_FALSE);
    }
    for (const auto& marker : overlay.markers) {
        drawBox(marker.center, marker.halfSize, marker.yaw);
    }
    for (const auto& point : overlay.exposedPoints) {
        drawBox(point.center, point.halfSize, point.yaw, 1.0f, {1.7f, 0.4f, 0.2f});
    }
    for (const auto& point : overlay.blockedPoints) {
        drawBox(point.center, point.halfSize, point.yaw, 1.0f, {0.4f, 1.4f, 0.6f});
    }
    glUniform1i(useLightingLocation_, geometryPreview_ ? GL_FALSE : GL_TRUE);
    drawFountainWater(surfaces, view, static_cast<float>(width)/height, overlay.waterTime);
    drawGlass(surfaces, view, static_cast<float>(width)/height);
    if (overlay.particles) drawParticles(*overlay.particles, view);
    if (postProcessing_) {
        if (overlay.environmentLights && look_ && decorationBatch_ != 0)
            drawEnvironment(overlay,view,static_cast<float>(width)/height,surfaces,
                            moon!=scene.lights.end() && moon->enabled ? &*moon : nullptr,moonSlot,matrices);
        auto effects = postEffects_;
        if (scene.look && !look_) effects.bloom = false;
        postProcess_.present(effects, look_, overlay.danger, overlay.environment.grading);
    }
}

void Renderer::verifyCratePixels(int occupiedX, int vacantX, int y, float brightness) const {
    const float expected[3] = {front[0] * brightness, front[1] * brightness,
                               front[2] * brightness};
    expectPixelColor(occupiedX, y, expected, "Scene test failed: crate missing at expected position");
    expectPixelColor(vacantX, y, background, "Scene test failed: expected empty crate position");
}

void Renderer::verifyPlayerCentered(int width, int height) const {
    expectPixelColor(width / 2, height / 2, back, "Camera test failed: expected the player's back at screen center");
}

void Renderer::verifySquareProjection(int width, int height) const {
    const int horizontal = frontPixelCount(0, height / 2, width, 1);
    const int vertical = frontPixelCount(width / 2, 0, 1, height);
    if (horizontal == 0 || vertical == 0 || std::abs(horizontal - vertical) > 1) {
        throw std::runtime_error("Resize test failed: projected square is distorted");
    }
    std::printf("Framebuffer %dx%d: square %dx%d pixels\n", width, height, horizontal, vertical);
}
}

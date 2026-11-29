#include "Renderer.hpp"

#include "../app/ThirdPersonCamera.hpp"
#include "../scene/SceneSnapshot.hpp"

#include <GL/glew.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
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
constexpr float shadowNearPlane = 0.20f;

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
}

Renderer::BoxUniforms::BoxUniforms(const ShaderProgram& program)
    : center(program.uniformLocation("uCenter")),
      halfSize(program.uniformLocation("uHalfSize")),
      rotation(program.uniformLocation("uRotation")) {}

Renderer::Renderer(const std::filesystem::path& assetRoot)
    : shader_(assetRoot / "shaders/forward/cube.vert", assetRoot / "shaders/forward/cube.frag"),
      depthShader_(assetRoot / "shaders/forward/cube.vert", assetRoot / "shaders/shadow/depth.frag"),
      debugShader_(assetRoot / "shaders/shadow/debug.vert", assetRoot / "shaders/shadow/debug.frag"),
      boxUniforms_(shader_),
      depthBoxUniforms_(depthShader_),
      viewProjectionLocation_(shader_.uniformLocation("uViewProjection")),
      depthViewProjectionLocation_(depthShader_.uniformLocation("uViewProjection")),
      brightnessLocation_(shader_.uniformLocation("uBrightness")),
      useLightingLocation_(shader_.uniformLocation("uUseLighting")),
      lightViewProjectionLocation_(shader_.uniformLocation("uLightViewProjection")),
      lightPositionLocation_(shader_.uniformLocation("uLightPosition")),
      lightDirectionLocation_(shader_.uniformLocation("uLightDirection")),
      coneCosinesLocation_(shader_.uniformLocation("uConeCosines")),
      lightRangeLocation_(shader_.uniformLocation("uLightRange")),
      lightIntensityLocation_(shader_.uniformLocation("uLightIntensity")),
      debugDepthRangeLocation_(debugShader_.uniformLocation("uDepthRange")) {
    const int shadowDepthLocation = shader_.uniformLocation("uShadowDepth");
    const int debugDepthLocation = debugShader_.uniformLocation("uShadowDepth");
    shader_.bind();
    glUniform1i(shadowDepthLocation, 0);
    debugShader_.bind();
    glUniform1i(debugDepthLocation, 0);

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
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glClearColor(background[0], background[1], background[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    shader_.bind();
    const auto projection = viewProjection(view, static_cast<float>(width) / height, 1.73f, 0.1f, 100.0f);
    glUniformMatrix4fv(viewProjectionLocation_, 1, GL_FALSE, projection.data());
    glUniform1i(useLightingLocation_, GL_FALSE);
    glBindVertexArray(vertexArray_);
}

void Renderer::drawBox(Vec3 center, Vec3 halfSize, float yaw, float brightness) const {
    glUniform1f(brightnessLocation_, brightness);
    drawGeometry({center, halfSize, yaw}, boxUniforms_);
}

void Renderer::drawGeometry(const Transform& transform, const BoxUniforms& uniforms) const {
    setVector(uniforms.center, transform.center);
    setVector(uniforms.halfSize, transform.halfSize);
    glUniform2f(uniforms.rotation, std::cos(transform.yaw), std::sin(transform.yaw));
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_SHORT, nullptr);
}

void Renderer::verifyDepth(int width, int height) const {
    // The rear face is submitted last. Without depth testing, it overwrites this pixel.
    expectPixelColor(0, 0, background, "Framebuffer smoke test failed: expected the background color");
    expectPixelColor(width / 2, height / 2, front, "Depth smoke test failed: expected the front face");
}

void Renderer::drawScene(const SceneSnapshot& scene) const {
    for (const SceneBox& box : scene.boxes) {
        const Transform& pose = box.transform;
        drawBox(pose.center, pose.halfSize, pose.yaw, box.brightness);
    }
}

void Renderer::drawLitScene(int width, int height, const CameraView& view, const SceneSnapshot& scene,
                            const Transform& player, bool showDepth) const {
    const SceneLight& light = scene.light;
    const Vec3 forward = normalized(light.direction);
    const Vec3 referenceUp = std::abs(forward.y) > 0.99f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
    const Vec3 right = normalized(cross(forward, referenceUp));
    const CameraView lightView{light.position, right, cross(right, forward), forward};
    const auto lightProjection = viewProjection(lightView, 1.0f, 1.0f / std::tan(light.outerAngle),
                                                 shadowNearPlane, light.range);

    if (light.enabled || showDepth) {
        shadowPass_.begin();
        if (light.enabled) {
            depthShader_.bind();
            glUniformMatrix4fv(depthViewProjectionLocation_, 1, GL_FALSE, lightProjection.data());
            glBindVertexArray(vertexArray_);
            for (const SceneBox& box : scene.boxes) {
                // The emitter starts inside its own fixture.
                if (box.id != light.source) {
                    drawGeometry(box.transform, depthBoxUniforms_);
                }
            }
            drawGeometry(player, depthBoxUniforms_);
        }
        shadowPass_.end();
    }

    if (showDepth) {
        glDisable(GL_DEPTH_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        const int side = std::min(width, height);
        glViewport((width - side) / 2, (height - side) / 2, side, side);
        debugShader_.bind();
        glUniform2f(debugDepthRangeLocation_, shadowNearPlane, light.range);
        shadowPass_.bindDepthTexture();
        glBindVertexArray(vertexArray_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        return;
    }

    beginFrame(width, height, view);
    glUniform1i(useLightingLocation_, GL_TRUE);
    glUniformMatrix4fv(lightViewProjectionLocation_, 1, GL_FALSE, lightProjection.data());
    setVector(lightPositionLocation_, light.position);
    setVector(lightDirectionLocation_, forward);
    glUniform2f(coneCosinesLocation_, std::cos(light.outerAngle), std::cos(light.innerAngle));
    glUniform1f(lightRangeLocation_, light.range);
    glUniform1f(lightIntensityLocation_, light.enabled ? light.intensity : 0.0f);
    shadowPass_.bindDepthTexture();
    drawScene(scene);
    drawBox(player.center, player.halfSize, player.yaw);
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

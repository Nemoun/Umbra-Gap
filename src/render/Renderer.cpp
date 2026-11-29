#include "Renderer.hpp"

#include "../app/ThirdPersonCamera.hpp"
#include "../scene/SceneSnapshot.hpp"

#include <GL/glew.h>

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
};

constexpr float halfExtent = 1.0f;
constexpr float background[3] = {0.125f, 0.25f, 0.375f};
constexpr float front[3] = {0.25f, 0.8f, 0.7f};
constexpr float back[3] = {0.8f, 0.25f, 0.45f};

constexpr Vertex vertex(float x, float y, float z, const float (&color)[3]) {
    return {{x, y, z}, {color[0], color[1], color[2]}};
}

constexpr std::array<Vertex, 24> cubeVertices() {
    constexpr float left[3] = {0.35f, 0.48f, 0.8f};
    constexpr float right[3] = {0.94f, 0.63f, 0.29f};
    constexpr float top[3] = {0.58f, 0.68f, 0.93f};
    constexpr float bottom[3] = {0.32f, 0.42f, 0.55f};
    return {{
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
}

Renderer::Renderer(const std::filesystem::path& assetRoot)
    : shader_(assetRoot / "shaders/forward/cube.vert", assetRoot / "shaders/forward/cube.frag"),
      aspectLocation_(shader_.uniformLocation("uAspect")),
      eyeLocation_(shader_.uniformLocation("uEye")),
      rightLocation_(shader_.uniformLocation("uRight")),
      upLocation_(shader_.uniformLocation("uUp")),
      forwardLocation_(shader_.uniformLocation("uForward")),
      centerLocation_(shader_.uniformLocation("uCenter")),
      sizeLocation_(shader_.uniformLocation("uHalfSize")),
      rotationLocation_(shader_.uniformLocation("uRotation")),
      brightnessLocation_(shader_.uniformLocation("uBrightness")) {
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
    glUniform1f(aspectLocation_, static_cast<float>(width) / height);
    setVector(eyeLocation_, view.eye);
    setVector(rightLocation_, view.right);
    setVector(upLocation_, view.up);
    setVector(forwardLocation_, view.forward);
    glBindVertexArray(vertexArray_);
}

void Renderer::drawBox(Vec3 center, Vec3 halfSize, float yaw, float brightness) const {
    setVector(centerLocation_, center);
    setVector(sizeLocation_, halfSize);
    glUniform2f(rotationLocation_, std::cos(yaw), std::sin(yaw));
    glUniform1f(brightnessLocation_, brightness);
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

#include "Renderer.hpp"

#include <GL/glew.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace umbra {
namespace {
struct Vertex {
    float position[3];
    float color[3];
};

constexpr float halfExtent = 0.65f;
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

void expectPixelColor(int x, int y, const float (&expected)[3], const char* message) {
    std::array<unsigned char, 4> pixel{};
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
    for (std::size_t channel = 0; channel < 3; ++channel) {
        if (std::abs(pixel[channel] - expected[channel] * 255.0f) > 2.0f) {
            throw std::runtime_error(message);
        }
    }
}
}

Renderer::Renderer(const std::filesystem::path& assetRoot)
    : shader_(assetRoot / "shaders/forward/cube.vert", assetRoot / "shaders/forward/cube.frag"),
      rotationLocation_(shader_.uniformLocation("uRotation")),
      aspectLocation_(shader_.uniformLocation("uAspect")) {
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

void Renderer::draw(int width, int height, double seconds) const {
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glClearColor(background[0], background[1], background[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const double angle = seconds * 0.85;
    shader_.bind();
    glUniform2f(rotationLocation_, static_cast<float>(std::cos(angle)),
                static_cast<float>(std::sin(angle)));
    glUniform1f(aspectLocation_, static_cast<float>(width) / height);
    glBindVertexArray(vertexArray_);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_SHORT, nullptr);
}

void Renderer::verifyDepth(int width, int height) const {
    // The rear face is submitted last. Without depth testing, it overwrites this pixel.
    expectPixelColor(0, 0, background, "Framebuffer smoke test failed: expected the background color");
    expectPixelColor(width / 2, height / 2, front, "Depth smoke test failed: expected the front face");
}
}

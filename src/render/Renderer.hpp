#pragma once

#include "ShaderProgram.hpp"

namespace umbra {
class Renderer {
public:
    explicit Renderer(const std::filesystem::path& assetRoot);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void draw(int width, int height, double seconds) const;
    void verifyDepth(int width, int height) const;

private:
    ShaderProgram shader_;
    int rotationLocation_;
    int aspectLocation_;
    unsigned int vertexArray_ = 0;
    unsigned int vertexBuffer_ = 0;
    unsigned int indexBuffer_ = 0;
};
}

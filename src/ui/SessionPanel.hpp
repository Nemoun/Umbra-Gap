#pragma once

#include "../render/ShaderProgram.hpp"

#include <memory>
#include <string>

namespace umbra {
class SessionPanel {
public:
    explicit SessionPanel(const std::filesystem::path& assetRoot);
    ~SessionPanel();

    void draw(int width, int height, const std::string& heading,
              const std::string& detail, const std::string& controls, bool centered);

private:
    struct Bitmap;
    ShaderProgram shader_;
    std::unique_ptr<Bitmap> bitmap_;
    unsigned int texture_ = 0;
    unsigned int vertexArray_ = 0;
    std::string previousText_;
};
}

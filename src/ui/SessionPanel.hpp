#pragma once

#include "../render/ShaderProgram.hpp"

#include <memory>
#include <string>

namespace umbra {
enum class PanelPosition { Center, TopLeft, BottomRight };

class SessionPanel {
public:
    explicit SessionPanel(const std::filesystem::path& assetRoot);
    ~SessionPanel();
    void drawReticle(int width, int height, bool target);

    void draw(int width, int height, const std::string& heading,
              const std::string& detail, const std::string& controls, PanelPosition position,
              float exposure = -1.0f, float alert = -1.0f);

private:
    struct Bitmap;
    ShaderProgram shader_;
    std::unique_ptr<Bitmap> bitmap_;
    unsigned int texture_ = 0;
    unsigned int vertexArray_ = 0;
    int reticle_ = -1;
    int meters_ = -1;
    std::string previousText_;
};
}

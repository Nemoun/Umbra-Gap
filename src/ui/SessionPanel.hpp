#pragma once

#include "UiCanvas.hpp"

#include <string>

namespace umbra {
enum class PanelPosition { Center, TopLeft, BottomRight };

class SessionPanel {
public:
    SessionPanel(const std::filesystem::path& assetRoot, UiCanvas& canvas);
    ~SessionPanel();
    float hudScale = 1;
    void drawReticle(int width, int height, bool target);

    void draw(int width, int height, const std::string& heading,
              const std::string& detail, const std::string& controls, PanelPosition position,
              float exposure = -1.0f, float alert = -1.0f);

private:
    UiCanvas& canvas_;
    ShaderProgram shader_;
    unsigned int vertexArray_ = 0;
    int reticle_ = -1;
    std::string previousText_;
};
}

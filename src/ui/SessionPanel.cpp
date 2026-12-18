#include "SessionPanel.hpp"

#include <GL/glew.h>

#include <algorithm>

namespace umbra {
SessionPanel::SessionPanel(const std::filesystem::path& root, UiCanvas& canvas)
    : canvas_(canvas), shader_(root / "shaders/shadow/debug.vert", root / "shaders/ui/session.frag") {
    reticle_ = shader_.uniformLocation("uReticle");
    glGenVertexArrays(1, &vertexArray_);
}

SessionPanel::~SessionPanel() {
    glDeleteVertexArrays(1, &vertexArray_);
}

void SessionPanel::drawReticle(int width, int height, bool target) {
    constexpr int size = 19;
    if (width < size || height < size) return;
    glViewport((width - size) / 2, (height - size) / 2, size, size);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    shader_.bind();
    glUniform1i(reticle_, target ? 2 : 1);
    glBindVertexArray(vertexArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUniform1i(reticle_, 0);
    glDisable(GL_BLEND);
    glViewport(0, 0, width, height);
}

void SessionPanel::draw(int width, int height, const std::string& heading,
                        const std::string& detail, const std::string& controls, PanelPosition position,
                        float exposure, float alert) {
    previousText_ = heading + '\n' + detail + '\n' + controls;
    const bool centered = position == PanelPosition::Center;
    const float scale = std::min(width/1280.f, height/720.f) *
        (position == PanelPosition::TopLeft ? hudScale : 1.f);
    const float w = width/scale, h = height/scale;
    const float maxWidth = std::min(w-48, centered ? 900.f : w*.52f);
    struct Row { std::wstring_view line; float size; };
    std::vector<Row> rows;
    float wide = 0, tall = 38;
    // Existing gameplay/debug strings are printable ASCII. New menus use wide literals.
    const std::wstring lines[]{std::wstring(heading.begin(),heading.end()),
        std::wstring(detail.begin(),detail.end()), std::wstring(controls.begin(),controls.end())};
    for (int i=0; i<3; ++i) {
        const float size = i ? 19.f : 26.f;
        for (auto line : canvas_.wrap(lines[i], size, maxWidth-44)) {
            rows.push_back({line,size});
            wide = std::max(wide,canvas_.measure(line,size));
            tall += size*1.45f;
        }
    }
    // Keep the diagnostic column stable as probe readings change width.
    wide += 44;
    if (position == PanelPosition::BottomRight) wide = std::max(460.f*1280/960, wide);
    const float x = centered ? (w-wide)/2 : position == PanelPosition::TopLeft ? 16 : w-wide-16;
    float y = centered ? (h-tall)/2 : position == PanelPosition::TopLeft ? 16 : h-tall-16;
    canvas_.begin(w,h);
    canvas_.box(x,y,wide,tall,15,0x10172e,.92f);
    if (position == PanelPosition::BottomRight)
        canvas_.box(x,y+12,6,tall-24,3,0x65d6bb);
    const auto meter = [&](float left, float value, unsigned color) {
        if (value < 0) return;
        const float length = (wide-58)*.5f;
        canvas_.box(left,y+tall-17,length,6,3,0x43485a);
        canvas_.box(left,y+tall-17,length*value,6,2,color);
    };
    meter(x+21,exposure,0x8ecfff);
    meter(x+wide*.5f+8,alert,0xf65463);
    y += 13;
    for (auto row : rows) {
        canvas_.text(row.line,x+22,y+row.size,row.size,0xf5f8ff);
        y += row.size*1.45f;
    }
    canvas_.flush();
}
}

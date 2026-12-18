#include "UiCanvas.hpp"

#include <GL/glew.h>

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace umbra {
UiCanvas::UiCanvas(const std::filesystem::path& root)
    : shader_(root / "shaders/ui/canvas.vert", root / "shaders/ui/canvas.frag") {
    std::ifstream in(root / "ui/menu.atlas", std::ios::binary);
    std::uint32_t count{};
    in.read(reinterpret_cast<char*>(&count), 4);
    if (count < 95 || count > 512) throw std::runtime_error("Invalid menu.atlas");
    for (unsigned i = 0; i < count; ++i) {
        std::uint16_t pair[2]{};
        in.read(reinterpret_cast<char*>(pair), 4);
        glyphs_[pair[0]] = {int(i), pair[1] / 80.f};
    }
    rows_ = (count + 15) / 16;
    std::vector<unsigned char> data(2048*128*rows_);
    if (!in.read(reinterpret_cast<char*>(data.data()), data.size())) throw std::runtime_error("Incomplete menu.atlas");
    shader_.bind();
    glUniform1i(shader_.uniformLocation("uAtlas"), 0);
    glGenTextures(1, &texture_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 2048, rows_*128, 0, GL_RED, GL_UNSIGNED_BYTE, data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 3);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenVertexArrays(1, &array_);
    glBindVertexArray(array_);
    glGenBuffers(1, &buffer_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    for (unsigned i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(i*4*sizeof(float)));
    }
    glBindVertexArray(0);
}

UiCanvas::~UiCanvas() {
    glDeleteBuffers(1, &buffer_);
    glDeleteVertexArrays(1, &array_);
    glDeleteTextures(1, &texture_);
}

void UiCanvas::begin(float width, float height) {
    width_ = width;
    height_ = height;
    vertices_.clear();
}

void UiCanvas::quad(float x, float y, float w, float h, float radius, Color c, float alpha,
                    Shape shape, int index) {
    for (int corner : {0, 2, 1, 1, 2, 3}) {
        const float i = corner & 1, j = corner >> 1;
        const bool glyph = shape == Letter || shape == Logo;
        const float u = glyph ? (index%16+i)/16 : i;
        const float v = glyph ? (index/16+j)/rows_ : j;
        const float shear = shape == Logo ? (.5f-j)*w*.10f : 0;
        vertices_.push_back({(x+i*w+shear)*2/width_-1, 1-(y+j*h)*2/height_, u, v,
            (c>>16)/255.f, ((c>>8)&255)/255.f, (c&255)/255.f, alpha, w,h,radius,float(shape)});
    }
}

void UiCanvas::box(float x, float y, float w, float h, float radius, Color c, float alpha, Shape shape) {
    quad(x,y,w,h,radius,c,alpha,shape,0);
}

float UiCanvas::measure(Text line, float size, float tracking) const {
    float width = 0;
    for (auto c : line) width += size*glyphs_.at(c).advance + tracking;
    return line.empty() ? 0 : width-tracking;
}

std::vector<UiCanvas::Text> UiCanvas::wrap(Text line, float size, float limit) const {
    std::vector<Text> lines;
    while (!line.empty()) {
        float width = 0;
        std::size_t n = 0, boundary = 0;
        for (; n < line.size(); ++n) {
            const auto c = line[n];
            width += size*glyphs_.at(c).advance;
            if (width > limit && n) break;
            if (c == ' ' || c >= 128) boundary = n+1;
        }
        if (n < line.size() && boundary) n = boundary;
        auto part = line.substr(0,n);
        while (!part.empty() && part.back() == ' ') part.remove_suffix(1);
        lines.push_back(part);
        line.remove_prefix(n);
        while (!line.empty() && line.front() == ' ') line.remove_prefix(1);
    }
    return lines;
}

void UiCanvas::text(Text line, float x, float baseline, float size, Color color,
                    float tracking, bool centered, bool logo) {
    if (centered) x -= .5f*measure(line,size,tracking);
    for (auto c : line) {
        const auto glyph = glyphs_.at(c);
        const float side = size*128/80;
        if (c != ' ') quad(x-size*.25f, baseline-size*94/80, side, side, 0, color, 1,
                           logo ? Logo : Letter, glyph.index);
        x += glyph.advance*size+tracking;
    }
}

void UiCanvas::flush(float opacity) {
    if (opacity < 1) for (auto& vertex : vertices_) vertex.a *= opacity;
    shader_.bind();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glBindVertexArray(array_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    glBufferData(GL_ARRAY_BUFFER, vertices_.size()*sizeof(Vertex), vertices_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices_.size()));
    glBindVertexArray(0);
    glDisable(GL_BLEND);
}
}

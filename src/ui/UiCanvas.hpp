#pragma once

#include "../render/ShaderProgram.hpp"

#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace umbra {
class UiCanvas {
public:
    using Text = std::wstring_view;
    using Color = std::uint32_t;
    enum Shape { Rect, Letter, Shade, Moon, Star, Play, Gear, Book, Power, Logo, Phase, Arc, Eye, Tick, Vase, Arrow, Diamond };
    explicit UiCanvas(const std::filesystem::path& root);
    ~UiCanvas();
    UiCanvas(const UiCanvas&) = delete;
    UiCanvas& operator=(const UiCanvas&) = delete;
    void begin(float width, float height);
    void flush(float opacity = 1);
    void box(float x, float y, float w, float h, float radius, Color color,
             float alpha = 1, Shape shape = Rect);
    float measure(Text text, float size, float tracking = 0) const;
    std::vector<Text> wrap(Text text, float size, float limit) const;
    void text(Text text, float x, float baseline, float size, Color color,
              float tracking = 0, bool centered = false, bool logo = false);
private:
    struct Vertex {
        float x, y, u, v, r, g, b, a, w, h, radius, shape;
    };
    struct Glyph { int index; float advance; };
    void quad(float x, float y, float w, float h, float radius, Color color, float alpha,
              Shape shape, int index);
    std::unordered_map<wchar_t, Glyph> glyphs_;
    std::vector<Vertex> vertices_;
    ShaderProgram shader_;
    unsigned int texture_ = 0, array_ = 0, buffer_ = 0;
    int rows_ = 0;
    float width_ = 0, height_ = 0;
};
}

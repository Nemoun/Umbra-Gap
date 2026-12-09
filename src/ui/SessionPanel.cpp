#include "SessionPanel.hpp"

#include <GL/glew.h>
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace umbra {
namespace {
constexpr int panelWidth = 640;
constexpr int panelHeight = 132;
}

struct SessionPanel::Bitmap {
    HDC dc = nullptr;
    HBITMAP image = nullptr;
    HGDIOBJ previous = nullptr;
    HFONT headingFont = nullptr;
    HFONT bodyFont = nullptr;
    void* pixels = nullptr;

    ~Bitmap() {
        if (previous) SelectObject(dc, previous);
        if (image) DeleteObject(image);
        if (headingFont) DeleteObject(headingFont);
        if (bodyFont) DeleteObject(bodyFont);
        if (dc) DeleteDC(dc);
    }

    void line(int y, HFONT font, const std::string& text) {
        const auto original = SelectObject(dc, font);
        TextOutA(dc, 24, y, text.c_str(), static_cast<int>(text.size()));
        SelectObject(dc, original);
    }
};

SessionPanel::SessionPanel(const std::filesystem::path& assetRoot)
    : shader_(assetRoot / "shaders/shadow/debug.vert", assetRoot / "shaders/ui/session.frag"),
      bitmap_(std::make_unique<Bitmap>()) {
    auto& bitmap = *bitmap_;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = panelWidth;
    info.bmiHeader.biHeight = -panelHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    bitmap.dc = CreateCompatibleDC(nullptr);
    bitmap.image = CreateDIBSection(bitmap.dc, &info, DIB_RGB_COLORS, &bitmap.pixels, nullptr, 0);
    bitmap.headingFont = CreateFontA(-34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                    OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                    DEFAULT_PITCH, "Segoe UI");
    bitmap.bodyFont = CreateFontA(-23, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                 DEFAULT_PITCH, "Segoe UI");
    if (!bitmap.dc || !bitmap.image || !bitmap.headingFont || !bitmap.bodyFont) {
        throw std::runtime_error("Cannot create session panel text bitmap");
    }
    bitmap.previous = SelectObject(bitmap.dc, bitmap.image);
    SetBkMode(bitmap.dc, TRANSPARENT);
    SetTextColor(bitmap.dc, RGB(255, 255, 255));

    const int sampler = shader_.uniformLocation("uText");
    reticle_ = shader_.uniformLocation("uReticle");
    meters_ = shader_.uniformLocation("uMeters");
    shader_.bind();
    glUniform1i(sampler, 0);
    glGenVertexArrays(1, &vertexArray_);
    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, panelWidth, panelHeight, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

SessionPanel::~SessionPanel() {
    glDeleteTextures(1, &texture_);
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
    const bool centered = position == PanelPosition::Center;
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);
    const std::string text = heading + '\n' + detail + '\n' + controls;
    if (text != previousText_) {
        auto& bitmap = *bitmap_;
        std::memset(bitmap.pixels, 0, panelWidth * panelHeight * 4);
        bitmap.line(12, bitmap.headingFont, heading);
        bitmap.line(58, bitmap.bodyFont, detail);
        bitmap.line(91, bitmap.bodyFont, controls);
        GdiFlush();
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, panelWidth, panelHeight, GL_BGRA,
                        GL_UNSIGNED_BYTE, bitmap.pixels);
        previousText_ = text;
    }

    const int w = std::min(centered ? panelWidth : 460, std::max(1, width - 24));
    const int h = std::clamp(w * panelHeight / panelWidth, 1, height);
    const int margin = std::min(12, width - w);
    const int x = centered ? (width - w) / 2 :
        position == PanelPosition::BottomRight ? width - w - margin : margin;
    const int y = centered ? (height - h) / 2 :
        position == PanelPosition::BottomRight ? std::min(12, height - h) : std::max(0, height - h - 12);
    glViewport(x, y, w, h);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    shader_.bind();
    glUniform2f(meters_, exposure, alert);
    glBindVertexArray(vertexArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glViewport(0, 0, width, height);
}
}

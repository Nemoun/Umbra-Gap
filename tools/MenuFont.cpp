// Offline Windows baker. Only --generate needs Noto Sans SC installed.
#include "../src/ui/MenuText.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <vector>

namespace umbra {
constexpr int cell = 128, em = 80, columns = 16;
std::set<wchar_t> repertoire() {
    std::set<wchar_t> chars;
    for (wchar_t c = 32; c < 127; ++c) chars.insert(c);
    const auto collect = [&](const auto& lines) {
        for (auto line : lines) chars.insert(line.begin(), line.end());
    };
    collect(menuText::home);
    collect(menuText::settings);
    collect(menuText::environmentItems);
    collect(menuText::pauseItems);
    collect(menuText::mission);
    collect(menuText::objectives);
    collect(menuText::shortGoals);
    collect(menuText::hud);
    collect(menuText::actions);
    collect(menuText::results);
    collect(menuText::ranks);
    collect(menuText::detectors);
    collect(menuText::controls);
    collect(menuText::extras);
    return chars;
}

void generate(const char* path) {
    const auto chars = repertoire();
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = cell;
    info.bmiHeader.biHeight = -cell;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    auto image = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    auto font = CreateFontW(-em, 0, 0, 0, 900, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                            DEFAULT_PITCH, L"Noto Sans SC");
    if (!dc || !image || !font) throw std::runtime_error("GDI initialization failed");
    auto oldImage = SelectObject(dc, image);
    auto oldFont = SelectObject(dc, font);
    wchar_t family[128]{};
    GetTextFaceW(dc, 128, family);
    if (std::wstring_view(family) != L"Noto Sans SC") throw std::runtime_error("Install Noto Sans SC first");
    SetTextAlign(dc, TA_BASELINE | TA_LEFT);
    SetTextColor(dc, RGB(255,255,255));
    SetBkMode(dc, TRANSPARENT);
    std::vector<unsigned char> atlas((chars.size()+columns-1)/columns * columns * cell * cell);
    std::vector<std::uint16_t> metrics;
    for (const wchar_t c : chars) {
        SIZE size{};
        WORD glyph = 0;
        if (GetGlyphIndicesW(dc, &c, 1, &glyph, GGI_MARK_NONEXISTING_GLYPHS) != 1 || glyph == 0xffff ||
            !GetTextExtentPoint32W(dc, &c, 1, &size)) throw std::runtime_error("Missing character");
        PatBlt(dc, 0, 0, cell, cell, BLACKNESS);
        TextOutW(dc, 20, 94, &c, 1);
        GdiFlush();
        const int index = int(metrics.size()/2);
        metrics.push_back(c);
        metrics.push_back(static_cast<std::uint16_t>(size.cx));
        bool ink = false;
        for (int y = 0; y < cell; ++y) for (int x = 0; x < cell; ++x) {
            const auto alpha = static_cast<unsigned char*>(bits)[(y*cell+x)*4+1];
            if (alpha && (x < 3 || x >= cell-3 || y < 3 || y >= cell-3))
                throw std::runtime_error("Glyph outside tile");
            ink |= alpha != 0;
            atlas[((index/columns*cell+y)*columns+index%columns)*cell+x] = alpha;
        }
        if (!ink && c != ' ') throw std::runtime_error("Blank glyph");
    }
    SelectObject(dc, oldFont);
    SelectObject(dc, oldImage);
    DeleteObject(image);
    DeleteObject(font);
    DeleteDC(dc);
    std::ofstream out(path, std::ios::binary);
    const std::uint32_t count = chars.size();
    out.write(reinterpret_cast<const char*>(&count), 4);
    out.write(reinterpret_cast<const char*>(metrics.data()), count*4);
    out.write(reinterpret_cast<const char*>(atlas.data()), atlas.size());
    if (!out) throw std::runtime_error("Cannot write atlas");
}
}

int main(int argc, char** argv) {
    using umbra::cell;
    using umbra::columns;
    if (argc != 3) return 2;
    try {
        if (std::string_view(argv[1]) == "--generate") umbra::generate(argv[2]);
        const auto chars = umbra::repertoire();
        std::ifstream in(argv[2], std::ios::binary);
        std::uint32_t count{};
        in.read(reinterpret_cast<char*>(&count), 4);
        if (count != chars.size()) throw std::runtime_error("Glyph count mismatch");
        for (auto c : chars) {
            std::uint16_t pair[2]{};
            in.read(reinterpret_cast<char*>(pair), 4);
            if (!in || pair[0] != c || !pair[1]) throw std::runtime_error("Missing glyph or metrics");
        }
        in.seekg(0, std::ios::end);
        const auto size = ((count+columns-1)/columns)*columns*cell*cell;
        if (in.tellg() != 4+count*4+size) throw std::runtime_error("Invalid atlas size");
        in.seekg(4+count*4);
        std::vector<unsigned char> pixels(size);
        if (!in.read(reinterpret_cast<char*>(pixels.data()), size)) throw std::runtime_error("Atlas read failed");
        int index = 0;
        for (auto c : chars) {
            const int start = ((index/columns)*cell*columns + index%columns)*cell;
            bool visible = false;
            for (int row = 0; row < cell && !visible; ++row) {
                auto begin = pixels.begin()+start+row*columns*cell;
                visible = std::any_of(begin, begin+cell, [](unsigned char value) { return value != 0; });
            }
            if (!visible && c != L' ') throw std::runtime_error("Blank glyph");
            ++index;
        }
        std::cout << "Menu atlas: " << count << " glyphs\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << ". Rebuild with menu_font --generate assets/ui/menu.atlas\n";
        return 1;
    }
}

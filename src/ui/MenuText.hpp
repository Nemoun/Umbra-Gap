#pragma once

#include <array>
#include <string_view>

namespace umbra::menuText {
using Text = std::wstring_view;
inline constexpr std::array<Text, 4> home{L"开始游戏", L"游戏设置", L"操作说明", L"退出游戏"};
inline constexpr std::array<Text, 5> settings{L"环境光遮蔽", L"泛光效果", L"体积光", L"轮廓描边", L"返回"};
inline constexpr std::array<Text, 7> controls{
    L"WASD    移动     Shift    奔跑     Ctrl    蹲行",
    L"鼠标    转动视角     V    切换人称",
    L"E    交互 / 抓取 / 释放      Q    投铃",
    L"C    俯视     Tab    守卫视角",
    L"Esc    暂停     R    重新开始",
    L"借助阴影避开守卫，取得青瓷后从西侧撤离。",
    L"返回"
};
inline constexpr Text title = L"影隙", select = L"选择", confirm = L"确认", quit = L"退出";
inline constexpr Text on = L"开", off = L"关", back = L"返回";
inline constexpr std::array extras{title, select, confirm, quit, on, off, back};
}

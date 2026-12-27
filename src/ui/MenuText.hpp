#pragma once

#include <array>
#include <string_view>

namespace umbra::menuText {
using Text = std::wstring_view;
inline constexpr std::array<Text, 4> home{L"开始游戏", L"游戏设置", L"操作说明", L"退出游戏"};
inline constexpr std::array<Text, 13> settings{
    L"环境光遮蔽", L"泛光效果", L"体积光", L"轮廓描边", L"全屏显示", L"鼠标灵敏度",
    L"HUD 缩放", L"游戏音效", L"危险渐晕", L"屏幕抖动", L"恢复默认值", L"环境效果", L"返回"};
inline constexpr std::array<Text, 15> environmentItems{
    L"灯下飞蛾", L"花园萤火虫", L"空气浮尘", L"庭院落叶", L"喷泉水雾与飞溅",
    L"植物风动", L"击灯惊飞", L"拖箱扬尘", L"区域调色增强", L"月光尘埃", L"展品微光", L"开场运镜", L"撤离运镜", L"环境音", L"返回"};
inline constexpr std::array<Text, 6> pauseItems{
    L"继续游戏", L"重新开始", L"游戏设置", L"操作说明", L"返回主菜单", L"退出游戏"};
inline constexpr std::array<Text, 9> mission{
    L"任务档案", L"取得馆藏青瓷", L"西侧装卸廊出口", L"借助阴影避开守卫，留意巡逻灯光。",
    L"开始行动", L"目标", L"撤离", L"游戏暂停", L"设置未能保存"};
inline constexpr std::array<Text, 9> results{
    L"行动暴露", L"成功撤离", L"重新尝试", L"再玩一次", L"本局用时", L"本局警戒", L"累计被发现", L"次", L"发现了你"};
inline constexpr std::array<Text, 4> ranks{L"无影无踪", L"潜行高手", L"顺利脱身", L"险中求生"};
inline constexpr std::array<Text, 9> detectors{
    L"主展厅守卫", L"庭院巡逻守卫", L"修复间守卫", L"庭院岗亭守卫", L"接待前厅守卫",
    L"安保门廊监控", L"装卸廊监控", L"守卫", L"监控"};
inline constexpr std::array<Text, 7> controls{
    L"WASD    移动     Shift    奔跑     Ctrl    蹲行",
    L"鼠标    转动视角     V    切换人称",
    L"E    交互 / 抓取 / 释放      Q    投铃",
    L"C    俯视     Tab    守卫视角",
    L"Esc    暂停     R    重新开始",
    L"借助阴影避开守卫，取得青瓷后从西侧撤离。",
    L"返回"
};
inline constexpr std::array<Text, 9> objectives{
    L"穿过庭院，进入博物馆", L"前往修复间", L"在北侧观察室升起展罩", L"等待展罩升起",
    L"从修复间进入主展厅", L"穿过展厅，前往藏品厅", L"从展柜取出青瓷", L"前往装卸廊", L"抵达西侧出口"};
inline constexpr std::array<Text, 9> shortGoals{
    L"进入博物馆", L"前往修复间", L"北侧观察室升罩", L"等待升罩", L"进入主展厅",
    L"前往藏品厅", L"取出青瓷", L"前往装卸廊", L"抵达西侧出口"};
inline constexpr std::array<Text, 13> hud{
    L"安全撤离", L"释放", L"投铃击灯", L"停机", L"升起展罩", L"取出青瓷", L"抓取灯座",
    L"抓取箱子", L"切换守卫视角", L"监控停机", L"投铃引开守卫", L"用箱子遮挡红光", L"秒"};
inline constexpr std::array<Text, 5> actions{L"抓取",L"升罩",L"取走",L"击灯",L"投铃"};
inline constexpr Text title = L"影隙", select = L"选择", confirm = L"确认", quit = L"退出";
inline constexpr Text on = L"开", off = L"关", back = L"返回";
inline constexpr Text skip = L"跳过";
inline constexpr std::array extras{skip, title, select, confirm, quit, on, off, back};
}

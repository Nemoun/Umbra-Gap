# v2 玻璃反射微调

正看玻璃时，玩家需要看清另一侧的人和物。斜看时，反射的窗格可以帮助判断玻璃的位置。按 I 可切换整套环境反射。下表两侧都开启反射，使用相同的相机和动作时刻。

## 实现

[前向片元着色器](../../assets/shaders/forward/cube.frag)的区域玻璃分支用视线与法线夹角的余弦计算反光。正视时余弦为 1，斜看时逐渐接近 0。原有菲涅尔项乘数从 0.33 调至 0.65，再加上 0.12 × (1 − 余弦)²。这样中间角度也能显出窗格。普通玻璃正视权重约从 1.32% 增至 2.6%，斜视上限由 7.2% 调至 15%。这些是线性环境光权重，不等于屏幕亮度。

沿用原透明度、边缘与混合补偿，不增加采样，不影响阴影或守卫检测。环境图是分区静态近似，不会映出移动的人物。旧馆和练习区沿用原路径。

## 复核

全量构建和 35 项 CTest 通过。用 museum-audit 的 v2-observation-shots 复核投铃位、操作位和升罩过程，用 v2-reflection-shots 复核斜视及展柜。控制台斜视有 175238 个像素加权亮度提高至少 4 级，正视操作位有 45133 个。按 (R+2G+B)/4 统计 1080p 帧。另测庭院步道、门廊，画面逐像素相同。

| 机位 | 原版 | 调整后 |
|---|---|---|
| 控制台斜视 | [前](../shots/M30e-glass/before_control.png) | [后](../shots/M30e-glass/after_control.png) |
| 主展柜 | [前](../shots/M30e-glass/before_case.png) | [后](../shots/M30e-glass/after_case.png) |
| 投铃转身 | [前](../shots/M30e-glass/before_bell_turn.png) | [后](../shots/M30e-glass/after_bell_turn.png) |
| 升罩中 | [前](../shots/M30e-glass/before_console_lifting.png) | [后](../shots/M30e-glass/after_console_lifting.png) |
| 升罩后 | [前](../shots/M30e-glass/before_console_raised.png) | [后](../shots/M30e-glass/after_console_raised.png) |
| 投铃位 | [前](../shots/M30e-glass/before_bell_window.png) | [后](../shots/M30e-glass/after_bell_window.png) |
| 控制台正面 | [前](../shots/M30e-glass/before_console_window.png) | [后](../shots/M30e-glass/after_console_window.png) |
| 岗亭侧窗 | [前](../shots/M30e-glass/before_w8.png) | [后](../shots/M30e-glass/after_w8.png) |
| 前厅 | [前](../shots/M30e-glass/before_foyer.png) | [后](../shots/M30e-glass/after_foyer.png) |
| 门口 | [前](../shots/M30e-glass/before_door.png) | [后](../shots/M30e-glass/after_door.png) |
| 修复间 | [前](../shots/M30e-glass/before_studio.png) | [后](../shots/M30e-glass/after_studio.png) |
| 低机位 | [前](../shots/M30e-glass/before_floor.png) | [后](../shots/M30e-glass/after_floor.png) |
| 装卸廊 | [前](../shots/M30e-glass/before_freight.png) | [后](../shots/M30e-glass/after_freight.png) |

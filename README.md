# 《影隙》Umbra Gap

基于 C++17 和 OpenGL 3.3 Core 的第三人称潜行解谜课程项目。当前完成 M12。按 Enter 从标题画面进入展厅，拿到展品后到达出口即可完成一轮。

## 首次配置与构建

在项目根目录打开 PowerShell，确保 MinGW-w64 的 gcc、g++、CMake 和 Ninja 位于 PATH。本机的图形依赖位于 `D:/soft/gl-libs`，目录中包含 `glew.c`、GLEW 和 GLFW 头文件、`lib/libglfw3dll.a` 与 `lib/glfw3.dll`。换机时将下方路径替换为对应位置。

```powershell
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release -DGL_LIBS_ROOT=D:/soft/gl-libs
cmake --build build
ctest --test-dir build --output-on-failure
```

## 日常运行

```powershell
.\build\umbra_gap.exe
```

修改源码或资源后，先运行 `cmake --build build`。构建会同步 GLFW 的 DLL 和资源。修改工具链或图形库路径时重新配置。

| 操作 | 按键 |
|---|---|
| 以镜头朝向为基准移动 | WASD |
| 绕角色转动镜头 | 移动鼠标 |
| 奔跑 / 蹲行 | 按住 Shift / Ctrl |
| 拿取附近展品，或抓取和释放箱子、灯座 | E |
| 箱子未被抓取时切换预设位置，用于调试 | B |
| 在跟随镜头和固定俯视镜头之间切换 | C |
| 开关聚光灯 | L |
| 开关聚光灯深度调试视图 | F2 |
| 在窗口标题栏显示或隐藏当前三点受光、CPU/GPU 同帧对照和读回延迟 | F3 |
| 从 JSON 重载当前区域，恢复场景、角色和镜头的初始状态 | R |
| 在展厅和庭院之间切换 | F4 |
| 暂停或恢复守卫行动与听觉响应，保留视线和警戒计算 | F5 |
| 沿镜头的水平方向投掷诱饵，俯视时朝画面上方 | Q |
| 开始、重试或再玩一轮 | Enter |
| 暂停或继续游玩，在标题画面退出 | Esc |
| 在标题、暂停、失败或通关界面退出 | X |
| 随时退出窗口 | Alt+F4 或关闭窗口 |

按 C 固定镜头，再按 B 对照箱子与地面阴影的位置，按 L 检查关灯后仅保留环境光。按 F2 可看聚光灯视角的灰度深度图，越近越亮。

初始视角下，薄墙在左前方，玻璃展柜在右前方。可按 Shift 冲向薄墙，再斜向移动检查沿墙滑动。用鼠标转动跟随镜头，墙挡住镜头时跟随距离会自动缩短。玻璃和底座都挡路，玻璃透光，底座投射阴影。

进入游戏后按 C 切换俯视。这个视角下 W 朝画面上方移动，A/D 朝左右移动。展厅出生点左前方两条地面标线围出的区域是撤离区。

1. 向左、再向上，走到箱子正下方附近。按 E，标题应显示 `Crate held`。按住 D 推到矮挡墙，角色和箱子应同时停下，标线之间应变暗。可按 A 拉回一点，再按 D 推回。按 E 释放后用 S 走开，箱子应留在原位。
2. 按 R，再按 C。用 W 走到灯柱正下方附近，按 E，标题应显示 `Lamp held`。按住 A 将灯座移到左端，灯柱和灯头应一起移动，箱子保持初始摆放，同一条标记通道应再次变暗。按 E 释放后可走开。

## 安装与验证

```powershell
cmake --install build --prefix dist
.\dist\umbra_gap.exe --smoke-test
.\dist\umbra_gap.exe --m2-test
.\dist\umbra_gap.exe --m3-test
.\dist\umbra_gap.exe --m4-test
.\dist\umbra_gap.exe --m5-test
.\dist\umbra_gap.exe --m6-test
.\dist\umbra_gap.exe --m7-test
.\dist\umbra_gap.exe --m8-test
.\dist\umbra_gap.exe --m9-test
.\dist\umbra_gap.exe --m10-test
.\dist\umbra_gap.exe --m11-test
.\dist\umbra_gap.exe --m12-test
```

冒烟测试需要可创建 OpenGL 3.3 Core 上下文的图形环境。它在隐藏窗口绘制一帧，读取角落和中心像素，分别校验背景色和近面遮挡远面。程序从可执行文件所在目录查找 `assets/`，可从其他工作目录启动。交付时整个 `dist/` 目录一起分发。

M2 测试以 30、60 和 144 Hz 的帧间隔分别推进一秒，校验每次前进 3 米。测试还验证镜头转动后前进方向随之改变、角色保持在画面中心，并在两种窗口尺寸下读取像素检查方块比例。

M3 测试验证移动箱子后新快照显示新位置、旧快照保留原位置，并读取画面像素检查箱子从左侧移动到右侧、重置后回到左侧。

M4 测试在固定镜头下读取两处地面像素，验证阴影随箱子换边、关灯后只剩环境光，并检查深度图的显示和清空。

M5 测试在同一帧采样全亮、半遮和全暗三组摆位，检查头、躯干和脚部读数、总受光排序和重置后的代次过滤。F3 显示当前读数对应的采样帧号、场景代次和读回延迟，延迟以帧计。

M6 测试验证连续扫掠和快跑都不会穿过薄墙、斜移能沿墙滑动、跟随镜头会缩短并恢复距离。测试还验证玻璃只阻挡实体和相机查询，以及底座会阻挡光线并产生 GPU 阴影。

M7 测试记录亮区、暗区和半影各自同帧的 CPU/GPU 三点值与加权总值，并模拟 GPU 读回延迟超过两帧。当前受光输入会使用 CPU 射线结果，直到收到同场景且足够新的 GPU 结果。F3 中 `Matched` 后的数值对应同一采样帧，标题左侧显示当前采用的结果和来源。

M8 测试覆盖抓取距离、推箱抵墙、拉回、释放、灯座移动和场景重置，并读回两种解法下标记通道的实际渲染亮度。

M9 验收时，启动后标题栏应显示 `Exhibition`。按 F4 进入 `Courtyard`，确认出现柱列、箱子换到另一侧且出生位置变化。再按 F4 返回展厅，移动灯和箱子后按 R，确认两者和角色恢复初始摆放。当前两个区域可通过 F4 独立查看。

纯数据校验可执行 `.\build\umbra_gap.exe --validate-level assets/levels/museum.json exhibition`，庭院使用 `courtyard`。文件路径、区域名和字段路径会出现在相应的错误信息中。

M10 验收时，按 F5 暂停巡逻，再按 F4 进入庭院。按 C 切换俯视，从出生点普通步行（只按 W）约一秒，在距守卫约 3 米处停下。开灯时，原地等待约 3–5 秒，标题栏应从 `Alert` 上升到 `Detected`。按 R 回到出生点，F5 的暂停状态会保留。先按 L 关灯，再重复同一段路线，在约 3 米处观察警戒保持 0%。

关灯时守卫仍有 2 米的基础探测距离。继续走近到约 1.5 米，只要还在视锥内且无遮挡，警戒就会上升。退回约 3 米，警戒会逐渐下降。若已经显示 `Detected`，按 R 清除本轮发现状态。最后按 F5 恢复巡逻。

M11 验收时，按 F4 进入庭院，确认标题栏没有 `Patrol held`。从出生点先按 L 关灯，按住 Ctrl+W 约半秒，应保持 `Patrol`。按 R 重载、再按 L 关灯，从出生点按 Shift+W 约四分之一秒然后停下，标题栏应显示 `Investigating`。

再按 R 重载，然后按 L 关灯、按 C 切到俯视。轻按 D 约 0.4 秒后停下，按 Q。观察小方块飞到前方地面，守卫在落地后走向它。原地等约 6 秒观察 `Investigating → Searching → Returning → Patrol`。这条路线把玩家留在基础探测范围之外，警戒应保持 0%。M11 的脚步和诱饵声以守卫可感知的事件实现，反馈通过画面和标题栏显示。

M12 手动验收可先按 Enter 开始、按 C 俯视。出生点左前方是撤离区，右前方玻璃展柜内的小方块是展品。空手进入撤离区会看到 `You still need the exhibit`。从展柜下方蹲行靠近，出现 `E Take exhibit` 后按 E，沿原路退回出生点附近，再走向撤离区，确认显示 `Escaped with the exhibit`、用时和警戒次数。

失败对照可按 F5 暂停守卫行动，再按 F4 进入庭院。保持灯亮，从出生点普通步行约一秒，在距守卫约 3 米处停下，等待 `Detected` 后按 Enter 重试。关灯且无遮挡、位于视锥内时，守卫仍有 2 米基础探测距离。游玩中可按 Esc 检查暂停，暂停时角色、守卫、警戒和计时冻结。连续重开三次可核对取物目标和警戒恢复初值，计时从头开始。

全部测试可用 `ctest --test-dir build --output-on-failure` 运行。测试注册在 `tests/CMakeLists.txt`，测试入口由 `umbra_gap.exe` 的命令行参数选择，测试流程位于 `src/app/Application.cpp`。

## 开发进度

代码按 `src/app`、`scene`、`physics`、`gameplay`、`render`、`ui` 分工，关卡和着色器放在 `assets/`。各模块的前置依赖、交付物和验收标准以[设计文档第 7 节](docs/design.md#7-模块里程碑与验收)为准。

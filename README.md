# 《影隙》Umbra Gap

基于 C++17 和 OpenGL 3.3 Core 的潜行解谜课程项目。按 Enter 从庭院开始。去前厅右侧修复间，在尽头的控制台按 E 升起展柜保护罩。回前厅靠近开关按 E 暂停主路监控。可以观察巡逻时机直接操作，也可以用 Q 投掷诱饵引开守卫。进入展厅按 E 取得青瓷，再拖动掩体穿过装卸廊撤离。

## 首次配置与构建

在项目根目录打开 PowerShell，确保 MinGW-w64 的 gcc、g++、CMake 和 Ninja 位于 PATH。本机的图形依赖位于 `D:/soft/gl-libs`，目录中包含 `glew.c`、GLEW 和 GLFW 头文件、`lib/libglfw3dll.a` 与 `lib/glfw3.dll`。换机时将下方路径替换为对应位置。

```powershell
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release -DGL_LIBS_ROOT=D:/soft/gl-libs
cmake --build build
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
| 操作监控开关、领取展品、抓取或释放箱子和灯座 | E |
| 箱子未被抓取时切换预设位置，用于调试 | B |
| 在玩家视角和固定俯视镜头之间切换 | C |
| 在第一人称和第三人称之间切换 | V |
| 开关完好的主聚光灯 | L |
| 显示灯、守卫视锥、监控范围、检测点和警戒信息 | F1 |
| 开关聚光灯深度调试视图 | F2 |
| 在窗口标题栏显示或隐藏当前三点受光、CPU/GPU 同帧对照和读回延迟 | F3 |
| 从 JSON 重载当前区域，恢复场景、角色和镜头的初始状态 | R |
| 切换练习区，按完整关卡 → 独立庭院 → 独立展厅循环 | F4 |
| 暂停或恢复守卫行动与听觉响应，保留视线和警戒计算 | F5 |
| 切换阴影缓存，在标题栏显示重绘数、复用数和 GPU 阴影耗时 | F6 |
| 开关聚光灯与监控探头的体积光 | F7 |
| 开关屏幕空间环境光遮蔽（SSAO） | F8 |
| 开关 Bloom 泛光 | F9 |
| 开关 HDR 色调映射 | F10 |
| 对照前厅壁灯的局部暖色补光 | K |
| 开关材质法线贴图 | F11 |
| 在原有材质粗糙度和统一粗糙度 0.72 之间切换 | F12 |
| 切换局部粗糙度遮罩 | M |
| 切换展柜附近的静态环境反射 | I |
| 投掷铃铛诱敌，准星变为金色菱形时投向主聚光灯 | Q |
| 依次查看各守卫视角，再返回玩家视角 | Tab |
| 开始、重试或再玩一轮 | Enter |
| 暂停或继续游玩，在标题画面退出 | Esc |
| 在标题、暂停、失败或通关界面退出 | X |
| 随时退出窗口 | Alt+F4 或关闭窗口 |

L 开关场景聚光灯，默认整关里的月光和手电继续照明。独立庭院和展厅使用单灯配置。

默认整关里的红色光束和投光提示监控区域。红光外缘留有缓冲，进入内侧时才会累积监控警戒。箱子和实墙会挡住红光，门廊探头停机时对应的红光熄灭。

## 安装

```powershell
cmake --install build --prefix dist
```

运行安装版时，将 `dist/` 内的程序及资源一起保留。

## 验证

构建后，在项目根目录运行全部 CTest 用例。

```powershell
ctest --test-dir build --output-on-failure
```

## 开发进度

代码按 `src/app`、`scene`、`physics`、`gameplay`、`render`、`ui` 分工，关卡和着色器放在 `assets/`。各模块的前置依赖、交付物和验收标准以[设计文档第 7 节](docs/design.md#7-模块里程碑与验收)为准。

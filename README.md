# 《影隙》Umbra Gap

基于 C++17 和 OpenGL 3.3 Core 的潜行解谜课程项目。潜入夜间博物馆，利用光影避开守卫与监控，取得青瓷并撤离。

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

游戏只有一条正式关卡，无需启动参数。按 Enter 查看任务档案，再按 Enter 开始行动。庭院岗亭可用 Q 投铃，在门廊靠近停机面板按 E。进入修复间北侧观察室，面朝左侧玻璃按 E 看展柜升罩，再经修复间西门进入展厅。用灯座或箱子制造阴影，取出展品后拖箱通过装卸廊。

修改源码或资源后，先运行 `cmake --build build`。构建会同步 GLFW 的 DLL 和资源。修改工具链或图形库路径时重新配置。

| 操作 | 按键 |
|---|---|
| 以镜头朝向为基准移动 | WASD |
| 绕角色转动镜头 | 移动鼠标 |
| 奔跑 / 蹲行 | 按住 Shift / Ctrl |
| 操作监控开关、领取展品、抓取或释放箱子和灯座 | E |
| 在玩家视角和固定俯视镜头之间切换 | C |
| 在第一人称和第三人称之间切换 | V |
| 显示灯、守卫视锥、监控范围、检测点和警戒信息 | F1 |
| 开关聚光灯深度调试视图 | F2 |
| 在窗口标题栏显示或隐藏当前三点受光、CPU/GPU 同帧对照和读回延迟 | F3 |
| 重载当前关卡并重开，保留第一或第三人称偏好，退出俯视和守卫视角 | R |
| 切换阴影缓存，在标题栏显示重绘数、复用数和 GPU 阴影耗时 | F6 |
| 开关聚光灯与监控探头的体积光 | F7 |
| 开关屏幕空间环境光遮蔽（SSAO），默认开启，F1 调试标题显示 GPU 耗时 | F8 |
| 开关 Bloom 泛光 | F9 |
| 开关 HDR 色调映射 | F10 |
| 开关轮廓描边，F1 调试标题显示 GPU 描边耗时 | O |
| 冻结现场并隐藏壁灯补光，再按一次恢复 | K |
| 开关材质法线贴图 | F11 |
| 在原有材质粗糙度和统一粗糙度 0.72 之间切换 | F12 |
| 切换局部粗糙度遮罩，也影响地表和建筑材质的粗糙度细节 | M |
| 切换分区域环境反射（默认开启） | I |
| 投掷铃铛诱敌。第一人称瞄准修复间工作台灯，出现菱形准星时可击碎灯泡 | Q |
| 依次查看各守卫视角，再返回玩家视角 | Tab |
| 主菜单选择与确认 | 鼠标悬停并单击，或 ↑↓ / W、S 选择后按 Enter |
| 设置页切换选项、调整灵敏度和 HUD 缩放 | ← / →，或点击数值两侧的箭头 |
| 确认任务、失败重试或再玩一轮 | Enter |
| 暂停或继续游玩，在菜单子页返回，在首页退出 | Esc |
| 在菜单、任务档案、失败或通关界面退出 | X |
| 随时退出窗口 | Alt+F4 或关闭窗口 |

从主菜单或暂停菜单打开游戏设置。更改会自动保存到 `%LOCALAPPDATA%\UmbraGap\settings.json`，可在设置页恢复默认值。危险渐晕和屏幕抖动目前只保存偏好，效果在 M31c 接入。

红色光束和投光提示监控区域。红光外缘留有缓冲，进入内侧时才会累积监控警戒。箱子和实墙会挡住红光，门廊探头停机时对应的红光熄灭。

## 安装

请安装到空目录，避免旧文件残留。只需分发安装目录，开发构建中的 `checks/` 包含测试和灰盒资源，详见 [M30h](docs/explain/M30h.md)。

```powershell
cmake --install build --prefix dist
```

双击 `dist/umbra_gap.exe` 启动，保留同目录的 DLL、资源和许可文件。

## 验证

构建后，在项目根目录运行全部 CTest 用例。

```powershell
ctest --test-dir build --output-on-failure
```

## 开发进度

代码按 `src/app`、`scene`、`physics`、`gameplay`、`render`、`ui` 分工，关卡和着色器放在 `assets/`。各模块的前置依赖、交付物和验收标准以[设计文档第 7 节](docs/design.md#7-模块里程碑与验收)为准。

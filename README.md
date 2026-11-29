# 《影隙》Umbra Gap

基于 C++17 和 OpenGL 3.3 Core 的第三人称潜行解谜课程项目。当前完成 M1。启动后会看到由外部 GLSL 着色器绘制的旋转立方体，按 Esc 或关闭窗口退出。下一模块 M2 将加入固定步长、动作输入和第三人称相机。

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

## 安装与验证

```powershell
cmake --install build --prefix dist
.\dist\umbra_gap.exe --smoke-test
```

冒烟测试需要可创建 OpenGL 3.3 Core 上下文的图形环境。它在隐藏窗口绘制一帧，读取角落和中心像素，分别校验背景色和近面遮挡远面。程序从可执行文件所在目录查找 `assets/`，可从其他工作目录启动。交付时整个 `dist/` 目录一起分发。

## 开发进度

代码按 `src/app`、`scene`、`physics`、`gameplay`、`render`、`ui` 分工，关卡和着色器放在 `assets/`。各模块的前置依赖、交付物和验收标准以[设计文档第 7 节](docs/design.md#7-模块里程碑与验收)为准。

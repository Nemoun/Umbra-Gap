# P0 实现讲解

P0 把「哪里显得空、暗或慢」变成可以在后续版本重跑的数字。关卡尺寸来自关卡文件实际摆放，路线、画面与计时取自游戏现有实现。

## 米数与门洞

JSON 的 halfSize 是盒子的半长。例如一段墙中心 x 为 7.8，半厚为 .15，朝内侧边缘是 7.65。对面墙内侧在 −7.65 时，两者之间有 15.30 m。门洞也从两侧门框的相向边缘求差。玩家要让胶囊整个通过，所以还要为左、右各留 .35 m。纹理的每米纹素数用原图像素宽乘每米平铺次数。128 像素的石灰石图每米重复 .36 次，因此为 46.08 纹素/m。[museum-audit.js](../../tools/museum-audit.js) · [cube.vert](../../assets/shaders/forward/cube.vert)

## 路线回放

每次让游戏的 Application 前进 1/60 秒。输入模拟普通步行、E 交互和沿轨拖箱，位置由游戏控制器及碰撞体决定。将相邻两步的 XZ 位移相加就是实际路程，可以把原地等待、碰墙滑动和拖箱分开。候选搜索令员工门入口、停机柱接近点、放箱点和等待取几组值。只有真正进入 Escaped 的候选参与排序。在每一步保存位置、警戒和停机时间后，可以检查路线哪一段需要潜行，也能定位相隔多久才再次发生决策。[museum-audit.cpp](../../tools/museum-audit.cpp) · [Application.cpp](../../src/app/Application.cpp)

## 像素与角色轮廓

相机以固定眼点注视固定位置。左右和向上的方向由向量叉积得到。截图先绘制正常画面和 HUD，再在同一视角分别采集关闭 Bloom、关闭体积光和隐藏角色表面的画面。两张图每个位置的亮度差表示这个因素在采样画面上的影响。例如把角色暂时隐藏后，同一个像素露出地面或墙面，便可比较角色和实际背景。隐藏角色时仍保留其原有投影。HSV 先按像素分类，再统计占比。HUD 标题单独用与游戏一致的 GDI 字体测量，避免仅凭截图辨认末尾字母。[museum-audit.cpp](../../tools/museum-audit.cpp) · [museum-audit.js](../../tools/museum-audit.js) · [SessionPanel.cpp](../../src/ui/SessionPanel.cpp)

## 资产和 GPU 计时

OBJ 的一个 n 边面载入时从一个顶点展开 (n-2) 个三角形，逐面加总可得到提交给网格缓冲的数量。JS 包装原生成器的文件写入，在内存中捕获输出并核对版本库中的资源。性能回放使用正常第三人称，审计程序在 OpenGL 绘制入口计数。GL 可以把命令排队，单测 CPU 提交时间会漏掉 GPU 的执行。全帧计时因而等到 GPU 完成，并用 GPU 自己的计时器量阴影。这个约定稳定可复测，也解释了为何结果不能直接换算成窗口 FPS。[museum-audit.js](../../tools/museum-audit.js) · [museum-audit.cpp](../../tools/museum-audit.cpp) · [ShadowPass.cpp](../../src/render/ShadowPass.cpp)

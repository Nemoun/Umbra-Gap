# M30c 修订 · 木纹跟随木板

装卸廊 54 号掩体有两层木纹。基础板缝已经跟着模型移动，M30c 的细节层却用片元在房间里的位置取样。拖箱时同一块板面经过不同的世界坐标，细纹就会从板上滑过去。

[Renderer.cpp](../../src/render/Renderer.cpp) 现在用 uObjectWood 标记 NightWood。对这种木质物件，[cube.frag](../../assets/shaders/forward/cube.frag) 的 surfaceFinish 直接使用 [cube.vert](../../assets/shaders/forward/cube.vert) 提供的 vMaterialUv。它按模型尺寸计算，再沿面内的两个方向投影，不包含物体在房间内的平移。一次采样同时取出明度、粗糙度和法线，三者一起移动。灯下产生的高光仍可随角度改变。展厅活动箱也适用，墙地面继续按原方式铺贴。

| 沿轨道位移 | 修复前 | 修复后 | 与起点纹理相关系数（前 → 后） |
|---|---|---|---|
| 0 | [前](../shots/M30c-wood/before_wood-0.png) | [后](../shots/M30c-wood/after_wood-0.png) | 基准 |
| 0.64 m | [前](../shots/M30c-wood/before_wood-64.png) | [后](../shots/M30c-wood/after_wood-64.png) | 0.6010 → 0.9997 |
| 1.27 m | [前](../shots/M30c-wood/before_wood-127.png) | [后](../shots/M30c-wood/after_wood-127.png) | 0.5988 → 0.9994 |

[回放夹具](../../tools/museum-v2-replay.hpp) 直接把掩体摆到三个位置，镜头随之等距平移。选非整周期距离以免重复纹理刚好重合。[统计工具](../../tools/museum-audit.js) 对板面中央绿色通道计算相隔五个像素的亮度差，比较差分图的归一化相关性，减少整体明暗变化的影响。复测命令为 ` .\tools\museum-audit.ps1 -Mode v2-wood-shots -Candidate after -Output docs/shots/M30c-wood`。实际交互另用四条完整路线回放验证。

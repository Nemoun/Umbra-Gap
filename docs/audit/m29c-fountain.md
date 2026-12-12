# M29c 庭院喷泉

喷泉从长廊左侧较远处移到出生点右前方的草坪，关卡坐标为 X −24.10、N 1.40。盆体横向直径 **2.22 m**、总高 **1.44 m**。圆盆占地由 **2.18 m × 2.18 m** 的简化碰撞盒覆盖，高度 **0.45 m**。附近两块踏石挪到盆外，石板主路保持贯通。实机审计沿 N 3.35 扫掠 10 m，角色胶囊通过，盆心位置能正确挡住角色。[摆位与代理](../../tools/level-v2-decor.js)

保留 P4 的 Poly Pizza 泉体，独立绘制三层水面，以及沿上、中两层盆缘下落的水带。落水高光随游戏时间向下移动，水面波纹从落水圈扩散。水面和水带通过同一泉体变换定位，随泉体一起做相机剔除。动画用会话时间驱动，暂停、继续和重开沿用游戏的会话状态。[水面网格生成](../../tools/author-fountain-water.js) · [水流着色器](../../assets/shaders/forward/cube.frag) · [会话时间接口](../../src/app/Application.cpp)

| 固定机位 | 第一帧 | 第二帧 |
|---|---|---|
| 从出生点看原位置和新位置 | [迁移前](../shots/M29c/before_fountain-entry.png) | [迁移后](../shots/M29c/after_fountain-entry.png) |
| 新位置近景 | [迁移前](../shots/M29c/before_fountain-close.png) | [迁移后](../shots/M29c/after_fountain-close.png) |
| 水带高光与涟漪 | [暂停前](../shots/M29c/fountain-motion-a.png) | [继续后](../shots/M29c/fountain-motion-b.png) |
| 暂停期间 | [刚暂停](../shots/M29c/fountain-paused-a.png) | [等待 23 帧](../shots/M29c/fountain-paused-b.png) |

近景固定取景从暂停前到继续后有 **11,459** 个像素变化超过 5 个色阶，暂停等待期间为 **0**。审计同时检查暂停前后会话时间增量。复跑可用 `tools/museum-audit.ps1 -Mode v2-fountain-shots -BeforeLevel <修改前正式关卡 JSON> -Output docs/shots/M29c`。

试玩时用 `.\build\umbra_gap.exe --museum-v2`，从出生点先沿石板走到喷泉旁，按 **V** 切到第一人称查看水带和涟漪，再按 **Esc** 暂停、继续。重点确认出生机位能读出喷泉的比例，正常行走不会蹭到盆体，近看水流有连续的下落方向。

## 自动复验

- Release 构建通过，32 项 CTest 全部通过，包含原门洞宽度、拖箱轨和四处必经断面验证。四条 GPU 路线均通关。
- G101 巡逻窗口扫测有 62 个采样起点满足半秒操作余量，等待点可安全等完整轮巡逻。禁用投铃的 95 条候选均在原岗亭断面被 G103 拦截。
- 1080p 同路线三次全帧 P95 为 2.359、2.415、2.429 ms，均低于 5.8 ms。本轮截图的两张暂停 PNG 哈希一致。

## 透水与高光修订

水面和水带移到已有透明阶段。水保留深度测试，并用半透明混合保留水后的石盆、草地和墙面。遮掉原资产的静水片，中央承托和喷口沿用石材色。正面水层更清，斜看时边缘略亮。沿水带向下移动的细亮纹和盆里断续扩散的涟漪由会话时间驱动。

| 固定机位 | 旧的实心水 | 新的半透明水 |
|---|---|---|
| 出生点 | [图](../shots/M29c/after_fountain-entry.png) | [图](../shots/M29c-water/after_fountain-entry.png) |
| 近景 | [图](../shots/M29c/after_fountain-close.png) | [图](../shots/M29c-water/after_fountain-close.png) |
| 同一时刻的落水 | [图](../shots/M29c/fountain-motion-a.png) | [图](../shots/M29c-water/fountain-motion-a.png) |

新版本另存[继续后的动画帧](../shots/M29c-water/fountain-motion-b.png)和[暂停对照](../shots/M29c-water/fountain-paused-b.png)。试玩可站到喷泉侧面，按 V 换第一人称，向水带后方的盆沿看边缘透射。

本轮 Release 构建和 32 项 CTest 通过。固定近景重放中，继续后的水面裁切区域有 42,003 个像素变化超过 5 个色阶，两张暂停 PNG 的哈希一致。三次 1080p 通关回放均通过，全帧 P95 为 2.722、2.652、2.697 ms。

## 石盆深度修复

半透明水露出了原泉体在三层盆内的几何缺口。生成器给每层补上闭合的石质盆底、内壁和底面。石件在不透明阶段写入深度，水面和落水在透明阶段保留深度测试。透过水读到的是近处的石盆，前方盆沿仍会挡住落水。

[修复前近景](../shots/M29c-water/after_fountain-close.png) · [修复后近景](../shots/M29c-basin/after_fountain-close.png) · [暂停后继续](../shots/M29c-basin/fountain-motion-b.png)

对每层沿四个方位读回深度，盆内最深命中点分别高出地面 0.355、0.795 和 1.222 m，位于各自的水面下方。取景覆盖池内视线和前侧盆沿。

修复后的 Release 构建、32 项 CTest 和三次 1080p 通关回放通过。三次全帧 P95 为 2.841、2.796、2.788 ms。恢复后的水流在近景裁切中有 38,991 个像素变化超过 5 个色阶，两张暂停 PNG 哈希一致。

## 闭合泉体修复

上次的近景只核对了水下盆底，漏掉了原模型在中、上层外壁留下的缺面。这次把三层盆、整圈盆沿、底座和支撑重新生成成完整石质网格。原有喷泉位姿与碰撞代理沿用，水面和落水仍走透明阶段。网格生成检查每条焊接后的有向边都由两个相反方向的三角面共用。

[旧外壁近景](../shots/M29c-basin/after_fountain-close.png) · [闭合泉体近景](../shots/M29c-closed/after_fountain-close.png)

| 360° 近景 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| 半圈 | [图](../shots/M29c-closed/fountain-side-1.png) | [图](../shots/M29c-closed/fountain-side-2.png) | [图](../shots/M29c-closed/fountain-side-3.png) | [图](../shots/M29c-closed/fountain-side-4.png) |
| 半圈 | [图](../shots/M29c-closed/fountain-side-5.png) | [图](../shots/M29c-closed/fountain-side-6.png) | [图](../shots/M29c-closed/fountain-side-7.png) | [图](../shots/M29c-closed/fountain-side-8.png) |

每层以 16 个方向从外侧读回深度。48 个测点全部命中相应外壁。由水面向下的最低命中点分别为 0.355、0.795、1.219 m。继续后水面近景有 48,804 个像素变化超过 5 个色阶，暂停时为 0。

Release 构建和 32 项 CTest 全部通过，暂停 PNG 哈希一致。三次 1080p 通关回放的全帧 P95 分别为 2.507、2.462、2.458 ms。

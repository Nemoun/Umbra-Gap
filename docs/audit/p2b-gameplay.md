# P2b 博物馆 v2 玩法验收

本文保留观察窗改动前的测量数据。新版路线与同机位证据见 [P2b 观察窗复验](p2b-observation.md)。

用 `.\build\umbra_gap.exe --museum-v2` 启动可玩关卡。156 个实体与 151 个碰撞盒由 P2a 几何和可玩配置一同展开。v1、练习区与 P2a 灰盒仍可通过原入口使用。原有 28 项 CTest 和新增 M27b 用例共 **29/29 通过**。新用例检查 B/C、D/F 灯槽、跨区 PBO 丢弃、CPU 后备、新代次 CPU/GPU 探针、公开调试键隔离、暂停、重开和五名守卫的碰撞扫掠。

## 灯和坐标

各区照明按 P1.1 表分配。B/C 实际并集是 U、LA、H101、H104 和 M200；D/F 是 U、H104、LF、LG 和 M200。两处分别使用 4 个受光槽和 1 个监控槽。七个相邻门洞都生成距门中心面各 0.32 m 的过渡带，进出过渡带也换代。监控逐步计时，离开活动槽期间仍会恢复停机计时，暂停时模拟冻结。

G104 的 X 方向路点沿用 25→19，巡线由 N=16.60 移到 N=20.04，避开接待台的实体碰撞。修复间工作台东边收至 X=32.65，增加位于 N=23.85–24.05 的端头屏风。G101、G104、G102 的听觉射线受实体遮挡，G103 保留原有投铃听觉和调查语义。G100 听觉距离为零。展厅灯座缩窄以免柱身截去近距离的低探测点，装卸探头抬至 Y=2.35 并调整观察架，保证光过玻璃后能投到运输道。

## 对照与禁用

下面的对照用真实玩家运动、道具轨道、守卫、探头和终局。徒步距离排除抓着任意轨道道具的位移，四条路线都抓箱移动了 24.00 m。两次单禁灯座和两次单禁箱子的对照均通关。

| 参观路线 | 造影解法 | 通关模拟时间（s） | 徒步（m） |
|---|---|---:|---:|
| 内环 | 灯座 | 89.57 | 187.65 |
| 内环 | 箱 | 89.08 | 188.42 |
| 外环 | 灯座 | 98.52 | 214.44 |
| 外环 | 箱 | 98.03 | 215.21 |

逐项禁用从标题后的同一初始状态重开。主矩阵以种子 0 扫相位 0–15.25 s，间隔 0.25 s。每项另测四种步态乘七条偏移，并在最外侧以 1/60 s 相位再测五次。步态包括走、跑、蹲和跑蹲混用，附带重复 E、投偏再投和参观环选择。候选栏只计真实到指定断面的模拟，提前被其它威胁发现及停滞另记。

| 禁用 | 目标断面失败 | 通关 | 其它发现 / 未验证 | 最接近穿越的被发现点 (X,N)，米 |
|---|---:|---:|---:|---|
| Q 投铃 | 95 / G103 | 0 | 0 / 0 | (8.78, 5.43) |
| 门廊停机 | 95 / 200 | 0 | 0 / 0 | (35.44, 15.43) |
| 展厅灯、箱均固定 | 95 / G100 | 0 | 0 / 0 | (20.08, 32.90) |
| 装卸箱固定 | 95 / 201 | 0 | 0 / 0 | (22.78, 51.74) |

边缘覆盖至门楼中心偏移约 ±1.02 m，门廊与展厅约 ±0.92 m，另加密靠边取样。装卸负例先绕过静止箱的东端，再沿多条 N 横截线尝试。有限候选提供运行时证据，P2a 的四处封断面搜索提供几何连通证据。[候选清单](p2b-data/v2-search.csv) · 最近失败轨迹 [岗亭](p2b-data/nearest-bell.csv)、[门廊](p2b-data/nearest-shutdown.csv)、[展厅](p2b-data/nearest-shadow.csv)、[装卸](p2b-data/nearest-drag.csv)

| 断面 | 最弱样本的未封顶警戒余量 |
|---|---:|
| 岗亭 | 45.33% |
| 门廊 | 44.50% |
| 展厅 | 36.00% |
| 装卸 | 520.50% |

余量表对每处九条侧向中心线分别使用站、蹲高度，以 5 m/s 的保守步距采样，按实际遮挡、受光和警戒增减积分，减去一帧进线和一帧出线。剔除初始箱身等不可进入位置。游戏本身仍在警戒达到 1 时结算发现。[余量样本](p2b-data/v2-margins.csv)

## 巡逻安全窗口

对等待点扫完整周期。每步从当前守卫站位开始检查，普通步速走过本段。输入余量要求立即出发、晚 0.25 s 与晚 0.50 s 都安全。候位等待整周期时，三个节点的全部样本均未失败。

| 守卫 | 周期（s） | 相位样本 | 可立即通过 | 有至少 0.50 s 余量 | 到下个有效样本的最大间隔（s） |
|---|---:|---:|---:|---:|---:|
| G101 | 15.45 | 62 | 62 | 62 | 0.25 |
| G104 | 10.91 | 44 | 40 | 38 | 1.75 |
| G102 | 14.55 | 59 | 14 | 12 | 11.80 |

G101 选用的贴南侧线路在各采样相位都能通过，灯束扫动的可读性和其余走线的风险由试玩确认。G102 是有明显等候需求的一段，玩家可以在屏风南侧等下一轮。[相位样本](p2b-data/v2-windows.csv)

## 节奏

目前最快成功的候选为 **74.90 s**，用内环和箱造影，脚下移动约 **188.42 m**，另拖装卸箱 24 m。相同输入的 GPU 回放复现了这组结果。成功回放经历了投铃、停机、造影与装卸，反向禁用也都在相应断面触发失败。时长低于 100–130 s 的快线目标，徒步距离落在 180–240 m 内。连续走线且提前知道开关和落点时，观察与操作的耗时明显低于 P1.1 的估算。首次游玩暂估 **3.5–5 分钟**。按 89–99 s 对照加首次找路、辨认投铃时机、试阴影和一次短重试作估算，待人工记时。M27b 保留为待节奏验收。

## 1080p 性能

RTX 4070 Laptop、Release、关闭 VSync。每次先预热 90 帧，以内环＋灯座的同一路线回放。完整运行 5,374 帧，表内包括输入模拟、主场景绘制、HUD 和 `glFinish`。体积光和色调映射开启。

| 运行 | 全关中位数 / P95（ms） | B/C 中位数 / P95（ms） | D/F 中位数 / P95（ms） |
|---|---:|---:|---:|
| 1 | 4.256 / 7.924 | 4.410 / 8.177 | 3.672 / 5.879 |
| 2 | 1.582 / 4.367 | 1.432 / 2.151 | 1.231 / 1.911 |
| 3 | 1.334 / 2.495 | 1.550 / 2.494 | 0.999 / 1.518 |

全关主场景绘制中位数 67、P95 150。B/C 为 142 / 145，D/F 为 117 / 123。九个 P95 均低于 8.3 ms，最高点 B/C 只余 0.123 ms。[性能数据](p2b-data/v2-play-performance.json)

## 截图与复跑

| 固定机位 | 灰盒 | 可玩版 |
|---|---|---|
| 岗亭亮带 | [前](../shots/P2b/before_gate.png) | [后](../shots/P2b/after_gate.png) |
| B/C 接缝 | [前](../shots/P2b/before_reception.png) | [后](../shots/P2b/after_reception.png) |
| 门廊红光 | [前](../shots/P2b/before_shutdown.png) | [后](../shots/P2b/after_shutdown.png) · [停机](../shots/P2b/detail_shutdown_off.png) |
| 修复间 | [前](../shots/P2b/before_workshop.png) | [后](../shots/P2b/after_workshop.png) |
| 造影通道 | [前](../shots/P2b/before_gallery.png) | [后](../shots/P2b/after_gallery.png) · [灯座](../shots/P2b/detail_gallery_lamp.png) · [箱](../shots/P2b/detail_gallery_box.png) |
| 装卸运输道 | [前](../shots/P2b/before_loading.png) | [后](../shots/P2b/after_loading.png) |

```powershell
node tools/author-level-v2.js --check
ctest --test-dir build --output-on-failure
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Route search -Level v2 -Output build/museum-audit-data
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Route search -Level v2 -Disable shadow -Phase 4 -PhaseStep 0.25 -Strategy run -Seed 0 -Output build/museum-audit-data
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Mode v2-windows -Output build/museum-audit-data
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Mode v2-margins -Output build/museum-audit-data
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Mode v2-play-benchmark -Output build/museum-audit-data
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Mode v2-play-shots -Output docs/shots/P2b
powershell -ExecutionPolicy Bypass -File tools/museum-audit.ps1 -Mode v2-play -Candidate inner:box:run -Output build/museum-audit-data
```

搜索输出 `v2-search.csv`、四个 `nearest-*.csv` 和八个正向对照轨迹。性能与候位输出 `v2-play-performance.json`、`v2-windows.csv` 和 `v2-margins.csv`。

## 作者试玩确认

1. 在岗亭从矮栏外各试一次投偏和投准。看到 G103 转身后再绕进门楼，确认落点和可过的时机容易辨认。
2. 在 B/C、D/F 两处慢走进退，观察红锥和邻室灯的边线。停机后按 Esc 等几秒再恢复，确认计时和守卫跟着冻结。经过修复间屏风和控制台后直接走 D5。
3. 各走一条参观环，分别用箱和灯座造影。对照调整前后的亮暗通道，留意 G100 约 2 m 的暗处基本探测范围。
4. 先试无遮蔽横穿装卸廊，再拖箱走完整条 24 m 轨道。确认结算、重开复位及第三人称镜头。记录首次通关和熟练通关各一次的实际时间，把等待、迷路和操作分别标注。

# M30 · 动作序列与回归

2026-12-12 · Windows Release · RTX 4070 Laptop GPU · OpenGL 3.3 Core · 1920×1080。

## 同机位序列

前图用 24b3c6c 的运行时代码和着色器，后图用 M30。复用 museum-audit 的真实帧缓冲，固定跟随偏移、朝向和模拟步。每行从左至右五帧，中心裁切后 2×2 降采样。跑步每隔 4 步，守卫、失败每隔 7 步，收取每隔 9 步，待机每隔 14 步，其余每隔 6 步。每步 1/60 秒。

| 动作 | 旧 | 新 |
|---|---|---|
| 走 | [改动前](../shots/P5/before_walk.png) | [改动后](../shots/P5/after_walk.png) |
| 跑 | [改动前](../shots/P5/before_run.png) | [改动后](../shots/P5/after_run.png) |
| 蹲行 | [改动前](../shots/P5/before_crouch.png) | [改动后](../shots/P5/after_crouch.png) |
| 装卸廊侧向拖箱 | [改动前](../shots/P5/before_push.png) | [改动后](../shots/P5/after_push.png) |
| 被发现 | [改动前](../shots/P5/before_caught.png) | [改动后](../shots/P5/after_caught.png) |
| 守卫状态 | [改动前](../shots/P5/before_guard.png) | [改动后](../shots/P5/after_guard.png) |
| 背影与围巾 | [改动前](../shots/P5/before_back.png) | [改动后](../shots/P5/after_back.png) |
| 待机 | [改动前](../shots/P5/before_idle.png) | [改动后](../shots/P5/after_idle.png) |
| 低速潜行 | [改动前](../shots/P5/before_sneak.png) | [改动后](../shots/P5/after_sneak.png) |
| 投铃 | [改动前](../shots/P5/before_throw.png) | [改动后](../shots/P5/after_throw.png) |
| 控制台 | [改动前](../shots/P5/before_press.png) | [改动后](../shots/P5/after_press.png) |
| 收取展品 | [改动前](../shots/P5/before_collect.png) | [改动后](../shots/P5/after_collect.png) |
| 失败界面 | [改动前](../shots/P5/before_panel.png) | [改动后](../shots/P5/after_panel.png) |

重拍当前版本用 `./tools/museum-audit.ps1 -Mode v2-motion -Candidate after -Output docs/shots/P5`。before 和 after 只决定文件前缀，须在各自构建上运行。守卫序列固定 G101 的位置并控制警戒值，失败序列从接近满警戒触发真实失败。收取序列从罩已升起开始。动作特写隐藏 HUD，失败界面另拍完整视口。潜行样例用低速回放输入，键盘正常步行进入守卫 4 m 内可见同样收步动作。

## 可读性

同 P3 六机位和隐藏角色的背景比较，表中为 ΔE76 的 P10 / 中位数，门槛 12 / 18。庭院守卫初版 P10 为 11.736，单纯提高补光仍不足，改用较暖的制服暗面。展柜玩家亮度差小于 16/255 的占比为 1.198%，目标 ≤ 15%。

| 机位 | 玩家 | 可见守卫 |
|---|---|---|
| 01-courtyard | 25.308 / 32.845 | 13.539 / 19.007 |
| 02-reception | 24.337 / 47.601 | 21.551 / 41.283 |
| 03-workshop | 30.496 / 50.769 | 39.954 / 60.444 |
| 04-exhibit | 37.982 / 48.975 | 画外或被遮挡 |
| 05-gallery-overhead | 16.655 / 28.325 | 画外或被遮挡 |
| 06-loading | 14.641 / 32.99 | 画外或被遮挡 |

## 功能与性能

- 全量构建与 33 项 CTest 通过。新增 m30_character_motion 检查支撑脚、转头、惯性、贴箱、两名持灯守卫、暂停、复位。侧向照明时头、躯干、脚探针从站到蹲分别下降 0.510、0.300、0.072 m。原 CPU/GPU、碰撞与结算断言保留。
- v2 搜索使用种子 0、相位步长 0.25 秒和全部策略。内环灯座 / 箱解 97.12 / 96.63 秒，外环 106.07 / 105.58 秒。各拖箱 24 m。单禁灯座或箱解各 2 条成功。禁投铃、停机、造影、撤离拖箱各 95 条，在 G103、200、G100、201 各自断面全部失败，未验证 0 条。内环用时仍低于 M27b 的 100 秒下限，保留原路线与判定。
- G101、G104、G102 每 0.25 秒扫完整周期，有 0.5 秒输入余量的起步相位分别为 62、38、14 个，等待整周期被发现的相位均为 0。
- 同一内环灯座路线三轮均实际撤离，徒步 210.306 m，每轮 5827 帧。首轮最大值在修复间观察室段，后两轮未复现同量级峰值。原因未定位。

| 轮次 | 全帧中位 ms | P95 ms | B/C P95 | D/F P95 | 峰值 ms | 超过 8.3 ms 帧数 |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 1.766 | 2.503 | 2.493 | 2.176 | 56.828 | 5 |
| 2 | 1.758 | 2.501 | 2.487 | 1.884 | 4.340 | 0 |
| 3 | 1.750 | 2.532 | 2.685 | 1.910 | 8.789 | 1 |

作者复核时请在庭院绕到背后看辨识度，转角急停观察带尾和脚底，在两种箱轨上反向推拉，再看起疑、失败和重开。留意首次进入观察室有无可感知卡顿。

## M30 补验 · 庭院灯下模型投影

| 固定机位 | 修改前 | 修改后 |
|---|---|---|
| 站立 | [前](../shots/P5-shadow/before_standing.png) | [后](../shots/P5-shadow/after_standing.png) |
| 迈步 | [前](../shots/P5-shadow/before_stride.png) | [后](../shots/P5-shadow/after_stride.png) |
| 蹲下 | [前](../shots/P5-shadow/before_crouched.png) | [后](../shots/P5-shadow/after_crouched.png) |
| 守卫移至灯下 | [前](../shots/P5-shadow/before_guard-shadow.png) | [后](../shots/P5-shadow/after_guard-shadow.png) |
| 隐藏玩家本体 | [前](../shots/P5-shadow/before_hidden.png) | [后](../shots/P5-shadow/after_hidden.png) |
| 靠近灯柱 | [前](../shots/P5-shadow/before_near.png) | [后](../shots/P5-shadow/after_near.png) |

用 v2-motion 的 after 模式复验。隐藏本体沿用外部固定相机，只切换第一人称的隐藏标志。在胶囊与灯不动时切换站立、迈步和站立，1080p 读回有 24,149 个像素的绿色通道变化超过 12/255（下限 500），复原后 RGB 完全一致。全量重建后 CTest 33/33 通过。
四条对照路线均撤离。RTX 4070 Laptop 1080p 内环灯座三轮均为 97.1167 s，全帧 P95 依次 2.968、3.004、3.046 ms，B/C 最高 3.344 ms，D/F 最高 2.635 ms。

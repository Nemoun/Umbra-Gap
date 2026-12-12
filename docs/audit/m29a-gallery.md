# M29a 主展厅第一人称样板

样板位于主展厅 G，从修复间经 D5 进入。新地砖每 0.5 m 一块，色泽有少量变化。浅倒角与凹缝用法线表现，粗糙度存入法线贴图的 Alpha 通道。填缝更哑，石面磨过的位置能接出较弱的高光。主展厅墙面使用原有灰泥和 M23 青色漆板材质，门套与窗台用浅色石材收边。顶梁两端补了支座。

墙面饰层由已有门窗的切段生成。踢脚线和上下墙接缝收在门洞边，窗台收在实体下墙内。样板的新增饰件使用纯视觉实体，原有碰撞和阴影代理继续支撑判定。[关卡生成器](../../tools/author-level-v2.js) · [地砖生成器](../../tools/author-night-textures.js)

| 同曝光第一人称机位 | 修改前 | 修改后 |
|---|---|---|
| D5 进场后低头看砖缝和亮区交界 | [图](../shots/M29a/before_gallery-floor.png) | [图](../shots/M29a/after_gallery-floor.png) |
| 靠近 W2 看漆面护墙、灰泥和石窗台 | [图](../shots/M29a/before_gallery-wall.png) | [图](../shots/M29a/after_gallery-wall.png) |
| 从展柜侧看现有关卡展灯斜照地面、墙面和梁端 | [图](../shots/M29a/before_gallery-raking.png) | [图](../shots/M29a/after_gallery-raking.png) |

运行 `.\build\umbra_gap.exe --museum-v2`。经修复间进入主展厅后按 **V** 切到第一人称。先低头横跨现有展灯照出的明暗边界，再贴近东墙 W2 左右移动。重点判断砖面纹理在走动时是否连续、墙板高光是否合适、W2 窗沿能否一眼读出厚度。最后沿正常路线取件撤离，确认新细节没有掩盖造影与玻璃边界。由作者确认材质样板后，再讨论修复间与装卸廊的推广。

复拍使用 `tools/museum-audit.ps1 -Mode v2-gallery-shots -BeforeLevel <修改前正式关卡 JSON> -Output docs/shots/M29a`。

## 验证记录

- Release 构建成功，32 项 CTest 全部通过。四条 GPU 通关回放用时 96.63–106.07 s，装卸箱轨均为 24 m。
- 与样板前的正式关卡逐项比较，188 个碰撞体的 ID、形状和坐标一致，玩法配置和 G 区外实体一致。新增饰面沿墙体和开口边缘布置。
- RTX 4070 Laptop 在 1080p 下三次完整回放的全帧 P95 分别为 3.061、3.066、3.075 ms，低于 5.8 ms 阶段上限。

## 全图推广

作者确认主展厅样板后，把同一套墙面切段、门窗收边和地面材质选择用于可玩 v2 的八个区域及附属空间。墙面分别在门洞和窗洞的位置断开，双面墙按两侧房间选择饰面。前厅和展区使用灰泥、青色漆板与带缝地砖。庭院和花园使用砂岩与石砌墙面，监控门廊使用深色下墙，修复间用木地面和木护墙，装卸区采用耐磨石面和深色墙脚。推广复用既有材质资源。

全关关卡实体由 534 增至 986。逐项对照确认 188 个碰撞体的 ID、尺寸与坐标一致，任务、灯表、巡逻、观察窗和其他玩法配置一致。墙上展签、画框和标识的后续布置见设计文档 M29d。

| 机位 | 推广前 | 推广后 |
|---|---|---|
| 庭院 | [图](../shots/M29a-rollout/before_01-courtyard.png) | [图](../shots/M29a-rollout/after_01-courtyard.png) |
| 前厅 | [图](../shots/M29a-rollout/before_02-reception.png) | [图](../shots/M29a-rollout/after_02-reception.png) |
| 修复间 | [图](../shots/M29a-rollout/before_03-workshop.png) | [图](../shots/M29a-rollout/after_03-workshop.png) |
| 取物展区 | [图](../shots/M29a-rollout/before_04-exhibit.png) | [图](../shots/M29a-rollout/after_04-exhibit.png) |
| 主展厅俯视 | [图](../shots/M29a-rollout/before_05-gallery-overhead.png) | [图](../shots/M29a-rollout/after_05-gallery-overhead.png) |
| 装卸廊 | [图](../shots/M29a-rollout/before_06-loading.png) | [图](../shots/M29a-rollout/after_06-loading.png) |

全图推广后的 Release 构建成功，32 项 CTest 通过。四条 GPU 回放均通关，模拟用时 96.63–106.07 s，装卸段拖箱 24 m。RTX 4070 Laptop 在同一路线、1080p 下三次全帧 P95 为 2.974、2.949、3.500 ms，均在 5.8 ms 的阶段预算内。

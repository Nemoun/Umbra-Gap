# 庭院与花园草坪

从出生点经岗亭到前厅入口铺连续的石板主路，石板外沿过渡到一条窄土边和冷绿草坪。长椅、树池和墙脚附近散布 20 丛矮草，单丛 15 片双面叶。草叶尺寸和朝向有小幅变化，复用场景的实例绘制和距离剔除。

地面仍用原来的实体和阴影几何。材质按世界坐标算到主路的距离，加局部噪声使草土交界不规则。远处淡出细叶纹理，减少行走时的闪烁。石板沿用展厅地砖的色图和法线，草叶的底色由着色器生成。草簇只负责画面，原有树篱、矮墙和岗亭玻璃继续提供碰撞、遮挡和视线提示。[地面着色器](../../assets/shaders/forward/cube.frag) · [草簇生成器](../../tools/author-courtyard-grass.js) · [关卡摆位](../../tools/level-v2-decor.js)

| 第一人称机位 | 前 | 后 |
|---|---|---|
| 出生点沿主路望向岗亭 | [图](../shots/M29a-lawn/before_lawn-entry.png) | [图](../shots/M29a-lawn/after_lawn-entry.png) |
| 左侧树池与石板过渡 | [图](../shots/M29a-lawn/before_lawn-edge.png) | [图](../shots/M29a-lawn/after_lawn-edge.png) |
| 花园进入前厅的门槛 | [图](../shots/M29a-lawn/before_lawn-garden.png) | [图](../shots/M29a-lawn/after_lawn-garden.png) |

试玩时用 `.\build\umbra_gap.exe --museum-v2` 进入，按 **V** 切第一人称。从出生点沿石板走到岗亭，短暂停在树池旁低头，检查草坪边缘和低草的比例。通过岗亭后看花园石板能否自然把视线带到前厅入口，同时核对隔窗观察和投铃时机。

复拍用 `tools/museum-audit.ps1 -Mode v2-lawn-shots -BeforeLevel <改动前正式关卡 JSON> -Output docs/shots/M29a-lawn`。

Release 构建成功，32 项 CTest 和四条 GPU 通关回放全部通过。对照确认 188 个碰撞体及灯光、守卫和交互配置一致。RTX 4070 Laptop 的三次 1080p 全关回放 P95 为 2.325、2.371、2.671 ms，均在 5.8 ms 的阶段预算内。

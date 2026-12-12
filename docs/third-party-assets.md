# 资源与依赖登记

## P1 新增项

| 名称 | 来源 | 许可证 | 用途 | 是否修改现有资源 |
|---|---|---|---|---|
| level-v2-plan.svg | [本仓库原创总平面](level-v2-plan.svg) | 项目原创文档图，未单独指定许可证 | P1 布局评审和 P2 坐标参考，不随运行时加载 | 新绘 |

P1 无新增第三方资源或库。

## P1.1 图稿证据

| 名称 | 来源 | 许可证 | 用途 | 是否修改现有资源 |
|---|---|---|---|---|
| before_plan.png / after_plan.png | [本仓库总平面及 P1.1 修订](level-v2-plan.svg) | 项目原创文档图，未单独指定许可证 | 同一世界视口对比门楼和通行线 | 从 P1 版与 P1.1 版 SVG 分别渲染 |

P1.1 无新增游戏资源或第三方库。

## P2a 项目自制资源

| 名称 | 来源 | 许可证 | 用途 | 是否修改现有资源 |
|---|---|---|---|---|
| museum-v2.json | [原创平面](level-v2-plan.svg)与[几何数据](../tools/level-v2-data.js) | 项目原创运行时数据，未单独指定许可证 | v2 灰盒预览 | 新生成，复用项目现有盒网格 |
| P2a 对照图 | [本仓库帧缓冲读回工具](../tools/museum-audit.cpp)与[原创平面](level-v2-plan.svg) | 项目原创文档图，未单独指定许可证 | 几何结构和同机位对照 | 新拍，平面并排图由已有 SVG 和新截图合成 |

本阶段无新增第三方库、网格、纹理或音频。

## P2b 项目自制资源

| 名称 | 来源 | 许可证 | 用途 | 是否修改现有资源 |
|---|---|---|---|---|
| museum-v2-play.json | [P2a 几何数据](../tools/level-v2-data.js)与[玩法配置](../tools/level-v2-play.js) | 项目原创运行时数据，未单独指定许可证 | v2 可玩关卡和回放 | 复用灰盒生成器，另行输出可玩版本 |
| P2b 前后对照图 | [仓库帧缓冲工具](../tools/museum-audit.cpp) | 项目原创文档图，未单独指定许可证 | 同机位核对区域灯、断面及造影 | 新拍，沿用原有渲染资源 |
| W8、W9、修复观察室与帧缓冲截图 | [可玩布局数据](../tools/level-v2-play.js)与[原有帧缓冲工具](../tools/museum-audit.cpp) | 项目原创几何与文档图，未单独指定许可证 | 看守卫转身与展柜升罩 | 更新可玩版关卡几何，复用玻璃材质和原有展柜边框，新增截图 |
| LF 工作台灯泡与对照图 | [可玩布局数据](../tools/level-v2-play.js)与[帧缓冲测试](../src/app/Application.cpp) | 项目原创几何与文档图，未单独指定许可证 | 投铃碎灯与同机位光照复验 | 新增灯泡碰撞体，复用已有灯泡、破灯和碎片绘制资源 |

## P3 项目自制资源

| 名称 | 来源 | 许可证 | 用途 | 是否修改现有资源 |
|---|---|---|---|---|
| night-tile、night-panel、night-wood TGA | [项目纹理生成脚本](../tools/author-night-textures.js) | 项目原创，未单独指定许可证 | v2 地砖、墙板、木材底色 | 新生成，使用已有的平面法线贴图 |
| 靛紫天空、星点、月盘和远景剪影 | [项目天空着色器](../assets/shaders/post/combine.frag) | 项目原创，未单独指定许可证 | v2 远景与庭院地平线 | 程序生成，保持旧天空支路 |
| P3 六机位前后对照 | [项目截图回放](../tools/museum-v2-replay.hpp) | 项目原创文档图，未单独指定许可证 | 画面与色彩验收 | 同机位新拍，以 P2b 可玩版为基线 |
| P3 夜景细调对照 | [项目截图回放](../tools/museum-v2-replay.hpp) | 项目原创文档图，未单独指定许可证 | 验证灯下和阴影的亮度差 | 四个同机位，以 P3 初版为基线 |

## P4 模型与材质

| 名称 | 来源 | 许可证 | 用途 | 修改 |
|---|---|---|---|---|
| Nature Kit 中的树木、灌木、花草、石件、花盆、雕塑与标牌 | [Kenney Nature Kit](https://kenney.nl/assets/nature-kit) | [CC0 1.0 原包声明](licenses/kenney-nature-kit-cc0.txt) | 庭院、花园和馆内展陈 | 米制、中心轴、逐角法线、P3 配色 |
| Fantasy Town Kit 中的树篱、柱灯、推车 | [Kenney Fantasy Town Kit](https://kenney.nl/assets/fantasy-town-kit) | [CC0 1.0 原包声明](licenses/kenney-fantasy-town-kit-cc0.txt) | 园林围合、导向轮廓、装卸 | 米制、逐角法线、源图集转共享色板 |
| Furniture Kit 中的座椅、室内盆栽、低架、书、纸箱、设备与灯具 | [Kenney Furniture Kit](https://kenney.nl/assets/furniture-kit) | [CC0 1.0 原包声明](licenses/kenney-furniture-kit-cc0.txt) | 前厅、安保、修复、展厅、藏品与装卸 | 米制、逐角法线、材质合并与配色 |
| Vase | [Poly by Google / Poly Pizza](https://poly.pizza/m/7img3RnfCzZ) | [CC BY 3.0 Unported](licenses/CC-BY-3.0.txt) | 展厅的三瓶配展 | 三角化、原点与尺寸、逐角法线、重配色 |
| Fountain | [Poly by Google / Poly Pizza](https://poly.pizza/m/4KKY7CmNe_r) | [CC BY 3.0 Unported](licenses/CC-BY-3.0.txt) | 庭院靠墙喷泉地标 | 三角化、清理微面、源图集重配色 |
| AngelStatue | [Zsky / Poly Pizza](https://poly.pizza/m/6v4CL0nKfT) | [CC BY 3.0 Unported](licenses/CC-BY-3.0.txt) | 藏品厅配展雕塑 | 原点与尺寸、逐角法线、重配色 |
| p4-palette.tga | [导入器](../tools/import-models.js)与[P3 色板](../tools/level-v2-look.js) | 项目生成色板，源作品许可见上 | 128×128 的区域配色纹理，所有 P4 网格共享 | 源颜色按材质语义与明暗分桶 |
| P4 六机位图与选型图 | [固定机位回放](../tools/museum-v2-replay.hpp)与[选型来源](audit/p4-selection.md) | 项目文档图，图内模型按对应源许可 | 选型及实装前后对照 | 新拍 |

逐件文件、来源和许可均列于[导入清单](../tools/import-manifest.json)。成品附带[署名汇总](licenses/ATTRIBUTION.md)。P4 的 OBJ、MTL 和 PNG 处理使用 Node 自带模块与现有加载器。

## M29a 主展厅材质样板

| 名称 | 来源 | 许可证 | 用途 | 修改 |
|---|---|---|---|---|
| gallery-tile.tga、gallery-tile-normal.tga | [项目纹理生成脚本](../tools/author-night-textures.js) | 项目原创，未单独指定许可证 | 主展厅石砖底色、砖缝和局部磨耗，共用法线与粗糙度贴图 | 新生成 |
| 主展厅及全图同机位对照 | [项目截图回放](../tools/museum-v2-replay.hpp) | 项目原创文档图，图内资产沿用对应许可 | 对照石砖、饰板、门窗收边、现有展灯的斜照与推广效果 | 样板三组，推广六组 |

### M29a 庭院与花园草坪

| 名称 | 来源 | 许可证 | 用途 | 修改 |
|---|---|---|---|---|
| grass-tuft.obj | [项目草簇生成脚本](../tools/author-courtyard-grass.js) | 项目原创，未单独指定许可证 | 庭院和花园边缘的 20 丛矮草 | 新生成，引用既有共享色板 |
| 草坪与草土过渡 | [项目地面着色器](../assets/shaders/forward/cube.frag) | 项目原创，未单独指定许可证 | 世界坐标下连续的草坪、土边与现有石板 | 程序生成，石板复用 M29a 贴图 |
| 草坪第一人称对照 | [项目截图回放](../tools/museum-v2-replay.hpp) | 项目原创文档图，图内资产沿用对应许可 | 出生视角、树池近景、前厅入口 | 三组新拍 |

### M29b 出生长廊路灯

| 名称 | 来源 | 许可证 | 用途 | 修改 |
|---|---|---|---|---|
| 长廊四盏路灯 | [P4 导入的 Kenney lantern](../tools/import-manifest.json) | CC0 1.0，见 P4 登记 | 长廊灯罩发光和第一盏灯的照地对照 | 保留原 OBJ，仅为四个场景实例标记玻璃自发光 |
| M29b 同机位对照 | [项目截图回放](../tools/museum-v2-replay.hpp) | 项目原创文档图，图内资产沿用对应许可 | 检查灯罩、光斑、接缝和岗亭观察窗 | 单灯四组，逐盏照地修订六组 |

### M29c 庭院喷泉

| 名称 | 来源 | 许可证 | 用途 | 修改 |
|---|---|---|---|---|
| Poly Fountain 泉体 | [P4 导入清单](../tools/import-manifest.json) | CC BY 3.0，见 P4 登记 | 出生长廊右侧草坪地标 | M29c 初版放大并迁移。闭合泉体修订使用原创整圈石盆和支撑 |
| fountain-water.obj、fountain-basin.obj 和水流着色 | [水网格生成](../tools/author-fountain-water.js) · [前向着色](../assets/shaders/forward/cube.frag) | 项目原创，未单独指定许可证 | 三层水面、沿盆缘落水和涟漪 | 新生成水面、水带、三层闭合石盆、底座和支撑 |
| M29c 同机位及动画帧 | [项目截图回放](../tools/museum-v2-replay.hpp) | 项目原创文档图，图内资产沿用对应许可 | 位移、缩放、透明水和暂停对照 | 原版、透明水与盆底修订各八张，闭合泉体修订十六张 |

### M30 角色与动作

| 名称 | 来源 | 许可证 | 用途 | 修改 |
|---|---|---|---|---|
| v2 角色组合、配色与动作曲线 | [部件生成](../tools/author-museum-assets.js) · [角色动画](../src/scene/CharacterMotion.cpp) | 项目原创，未单独指定许可证 | 玩家、守卫和交互动画 | 复用既有网格与材质，重新组合、调色和驱动，无新增外部文件 |
| P5 动作序列 | [截图夹具](../tools/museum-v2-replay.hpp) · [图表索引](audit/p5-motion.md) | 项目原创文档图，画面内各资产沿用原许可 | 同机位前后对比 | 从真实帧缓冲裁切、降采样并拼接 13 对序列 |
| P5 角色投影对照 | [回放夹具](../tools/museum-v2-replay.hpp) · [图索引](audit/p5-motion.md) | 项目原创建图，场景资产沿用各自许可 | 核对投影轮廓和姿态 | 六组原始帧转 PNG，无修图 |

### M30a · 博物馆入口

| 名称 | 来源 | 许可 | 用途 | 修改 |
|---|---|---|---|---|
| [月相门楼](../assets/models/moon-portal.obj) | [项目生成脚本](../tools/author-portal.js) | 项目原创，未单独授权 | D2 立面、门扇、铺装 | 程序生成，复用 P4 色板，无新增第三方贴图 |
| [四组对照图](explain/M30a.md) | [回放机位](../tools/museum-v2-replay.hpp) | 项目截图，画面中各资源沿用原许可 | 入口验收 | 帧缓冲转 PNG，未修图 |

### M30b · 主展厅样板

| 名称 | 来源 | 许可 | 用途 | 修改 |
|---|---|---|---|---|
| [展厅饰线与嵌饰](../assets/models/gallery-trim.obj) | [项目脚本](../tools/author-gallery-trim.js) | 项目原创，未单独授权 | G 护墙、檐线、角柱、拼花 | 原创几何，复用已有色板 |
| gallery-ashlar 与 gallery-ashlar-normal | [贴图生成脚本](../tools/author-night-textures.js) | 项目原创，未单独授权 | G 错缝石板 | 原创颜色及法线图，粗糙度存入 Alpha |
| [七组对照](explain/M30b.md) | [回放夹具](../tools/museum-v2-replay.hpp) | 项目截图，画面内资产沿用原许可 | 样板验收 | 帧缓冲转 PNG，无修图 |
| M30b-2～6 trim-{a,b,c,d,f,h,i}.obj | [区域脚本](../tools/author-regional-trim.js)、[截面生成器](../tools/author-gallery-trim.js) | 项目原创，未单独授权 | 墙面、立面及地面嵌饰 | 新建，沿用 P4 色板 |
| workshop-planks、loading-slab 及对应 -normal.tga | [贴图脚本](../tools/author-night-textures.js) | 项目原创，未单独授权 | 木板、混凝土 | 新建四张 TGA；室外复用原 gallery-ashlar |
| [推广对照及数据](shots/M30b-rollout/index.md) | [回放夹具](../tools/museum-v2-replay.hpp) | 项目截图和实测数据，画面内资产沿用原许可 | M30b-2～6 验收 | 帧缓冲转 PNG，无修图 |

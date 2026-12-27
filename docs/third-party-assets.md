# 资源与依赖登记

## M31a 字体

[字形图集](../assets/ui/menu.atlas)由本机 Windows 字体 Noto Sans SC 2.04（NotoSansSC-VF.ttf）以字重 900 栅格化生成。© 2014–2021 Adobe，保留字体名称 Source。随包提供 [SIL OFL 1.1](licenses/NotoSansSC-OFL.txt)。只分发菜单用字和可打印 ASCII 的灰度位图与字宽，未修改或打包原字体文件。

增加中文时，在 [MenuText.hpp](../src/ui/MenuText.hpp) 登记文案并确保[生成工具](../tools/MenuFont.cpp)收录对应字符串。安装 Noto Sans SC 后，在仓库根目录依次执行 `cmake --build build --target menu_font`、`.\build\menu_font.exe --generate assets/ui/menu.atlas`、`cmake --build build`。只检查和使用现有图集无需安装字体。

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

### M30c · v2 表面材质与草地

作者提供原包，来源按文件编号核对。[ambientCG 许可](https://docs.ambientcg.com/license/)和 [Poly Haven 许可](https://polyhaven.com/license/)均为 CC0 1.0。用[导入脚本](../tools/import-pbr.js)离线降采样、提取相对明度、合并粗糙度与 OpenGL 法线 XY，输出到 [textures/pbr](../assets/textures/pbr/)。原始 PNG、预览模型和材质工程不随游戏分发。

| 名称 | 来源 | 许可 | 用途 | 修改 |
|---|---|---|---|---|
| Marble012 | [ambientCG](https://ambientcg.com/view?id=Marble012) | CC0 1.0 | 展厅、前厅及门廊错缝石板 | 是，重映射并合图 |
| Plaster002 | [ambientCG](https://ambientcg.com/view?id=Plaster002) | CC0 1.0 | 室内上墙灰泥 | 是，重映射并合图 |
| Wood067 | [ambientCG](https://ambientcg.com/view?id=Wood067) | CC0 1.0 | 木护墙、展台及家具木纹 | 是，重映射并合图 |
| WoodFloor043 | [ambientCG](https://ambientcg.com/view?id=WoodFloor043) | CC0 1.0 | 修复间与观察间地板 | 是，等比缩放、纵向重复并合图 |
| Concrete031 | [ambientCG](https://ambientcg.com/view?id=Concrete031) | CC0 1.0 | 装卸廊地坪 | 是，重映射并合图 |
| Concrete044D | [ambientCG](https://ambientcg.com/view?id=Concrete044D) | CC0 1.0 | 板岩饰面和室外部分基座 | 是，重映射并合图 |
| Concrete046 | [ambientCG](https://ambientcg.com/view?id=Concrete046) | CC0 1.0 | 门楼、石质线脚、喷泉盆体 | 是，重映射并合图 |
| Metal010 | [ambientCG](https://ambientcg.com/view?id=Metal010) | CC0 1.0 | 钢肋、货架及手推车 | 是，重映射并合图 |
| PavingStones111 | [ambientCG](https://ambientcg.com/view?id=PavingStones111) | CC0 1.0 | 庭院和花园的步道 | 是，等比缩放、纵向重复并合图 |
| Grass007 | [ambientCG](https://ambientcg.com/view?id=Grass007) | CC0 1.0 | 草坪底色细节 | 是，重映射并合图 |
| Ground103 | [ambientCG](https://ambientcg.com/view?id=Ground103) | CC0 1.0 | 草地裸土 | 是，重映射并合图 |
| Gravel043 | [ambientCG](https://ambientcg.com/view?id=Gravel043) | CC0 1.0 | 道路边缘和喷泉外圈 | 是，重映射并合图 |
| sandy_gravel_02 | [Poly Haven](https://polyhaven.com/a/sandy_gravel_02) | CC0 1.0 | 碎石到泥土的过渡 | 是，提取 ARM 绿通道并合图 |
| sandstone_cracks | [Poly Haven](https://polyhaven.com/a/sandstone_cracks) | CC0 1.0 | 围墙下部石饰 | 是，提取 ARM 绿通道并合图 |
| [37 组画面对照与实测表](shots/M30c/index.md) | [项目回放工具](../tools/museum-v2-replay.hpp) | 项目自制，画面中原资产许可不变 | 复核材质、草地和光照 | 帧缓冲转 PNG，无修图 |

M30c 木纹修订的[三组跟拍](explain/M30c-wood.md)来自[项目回放工具](../tools/museum-v2-replay.hpp)，用于检查木板纹理滑动。项目自制截图，画面中素材沿用原许可，帧缓冲转 PNG，未修图。

M30d [八组 SSAO 对照与计时表](explain/M30d.md)由[项目回放工具](../tools/museum-v2-replay.hpp)生成，供墙角和家具接触效果验收。项目自制，原素材许可不变，帧缓冲转 PNG，未修图。

M30e [四套区域环境立方体贴图](../src/render/ArtAssets.cpp)为项目原创，由 regionalEnvironment 在运行时生成，用于室外、展馆、修复间与装卸廊的静态反射，未修改第三方资源。[十组对照与计时](explain/M30e.md)来自[项目回放工具](../tools/museum-v2-replay.hpp)，项目自制，原素材许可不变，帧缓冲转 PNG，未修图。

M30e-2 [前厅与展廊窗格、墙线脚](../tools/level-v2-play.js)及[同机位截图](explain/M30e-2.md)为项目自制。由关卡与线脚脚本重新生成，供斜射月光与投影验收。截图由项目回放工具读回，无修图，原素材沿用原许可。

M30e-3 [八盏壁灯配置](../tools/author-level-v2.js)与[对照截图](explain/M30e-3.md)为项目自制，沿用原灯罩模型及许可，未改第三方网格。配置用于区域照明，截图由[固定机位工具](../tools/museum-v2-replay.hpp)读回并转 PNG，未修图。

M30e-4 [主展柜组合与釉面](../src/render/Renderer.cpp)及[九组对照图](explain/M30e-4.md)为项目自制，复用[原有石材、黄铜、青瓷和网格](../tools/author-museum-assets.js)，仅调整组合和[着色](../assets/shaders/forward/cube.frag)。[工具](../tools/museum-v2-replay.hpp)读回画面转 PNG，未修图。原素材许可不变，未引入新库或外部资源。

M30f [区域墙面画、浮雕和导览字形](../tools/author-wall-art.js)为项目原创，用于 v2 八区陈设，生成到 gallery-trim.obj 和七个 trim 区域网格。复用原有色板，未修改第三方资源。由[回放工具](../tools/museum-v2-replay.hpp)读回的[对照截图](explain/M30f.md)为项目自制，转 PNG 后未修图。上述新增内容版权归项目作者，未另行授权，无新增第三方库。

### M32e 庭院环境音

[Summer night crickets loop](https://mixkit.co/free-sound-effects/crickets/)（Mixkit，1789），见 [Sound Effects Free License](https://mixkit.co/license/) 和[随包来源记录](licenses/mixkit-crickets.txt)。作者提供的 42 秒 WAV 在本地保留。合并左右声道，低通重采样至 22050 Hz，首尾做 0.2 秒等功率交叉淡化，去直流后调整至 RMS 215（16 位 PCM），得到 41.8 秒的 [night.wav](../assets/audio/night.wav)。其余本阶段新增音效由[项目脚本](../tools/author-sound.js)合成。

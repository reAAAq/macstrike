# CS:GO Legacy 的 Panorama 移植方案

适用版本为本机 1.38.7.9 资源、MacStrike 的提交 `0c223d34`，以及原生 Metal 客户端。本文以本地对局、简体中文和高帧率为首期目标。下文的开关、缓存和性能指标均为提案。

## 推荐决策

保留 RocketUI 的生命周期、输入和 Metal 渲染。开发期从本地游戏资源中按面板读取 Panorama XML、CSS 和图片，转换为当前 RmlUi 能加载的 RML、RCSS 与纹理。游戏状态直接从现有 C++ 数据模型取得。先交付血甲和武器弹药，面板可以分别回退。首版不引入 JS 引擎。

如果目标是原封不动运行整套 Panorama 脚本和游戏控件，优先查验是否有可用的原生运行时、游戏控件实现与对应版本的接口。下面的方案只能逐项达到兼容，不能保证原版任意页面直接运行。

### 为什么选这条路

- **现成运行时**。Kisak-Strike 作者解释过[当初选择 RocketUI 的原因](https://lwss.github.io/Kisak-Strike/)。[Strata Source](https://stratasource.org/) 确实使用 Valve 回移到 CS:GO 的 Panorama，但它的 FAQ 说明没有公开 SDK。[Momentum 的公开仓库](https://github.com/momentum-mod/panorama)提供布局、样式和前端脚本，依赖 Strata 的运行时。本次没有找到可直接链接到这份工程的公开 ARM64 运行时。
- **旧二进制**。本地只查到 [Panorama 接口](https://github.com/nillerusr/source-engine/blob/9f9a2053b7a449ec8389c3eeaad693aa113396ec/public/panorama/iuiengine.h)，没有匹配的运行库。即使另有 Intel 版动态库，Apple 也明确说明[同一进程不能混用 arm64 和 x86_64](https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment)。跨进程方案还要解决独立宿主、纹理交换、输入、同步和 C++ 对象边界。
- **网页容器**。[Momentum 的文档](https://github.com/momentum-mod/panorama#readme)说明 Panorama 的流式布局和缩放语义与标准 CSS 有明显差异。WebView 仍需补游戏控件、布局、事件、数据接口和合成路径。当前 HUD 已经能通过 [RocketUI](../Kisak-Strike/rocketui/rocketrenderGL.cpp) 向 [Metal](../Kisak-Strike/tometal/metal_ui.mm) 提交顶点和纹理，保留它能减少首版改动。
- **旧版 Scaleform**。本地 [CMake 文件](../Kisak-Strike/scaleformui/CMakeLists.txt) 明确说明缺少 SDK。它也不能解释这套 Panorama 资源。

## 本机实测与限制

读取 code.pbin（`game/csgo/panorama/code.pbin`），SHA-256 前缀为 `8d410e5ea5df`。ZIP 校验通过，共 726 项。302 个 XML 全部通过 XML 解析，207 个 JS 全部通过 macOS 的 [JSCheckScriptSyntax](https://developer.apple.com/documentation/javascriptcore/jscheckscriptsyntax%28_%3A_%3A_%3A_%3A_%3A%29)，其余为 213 个 CSS 和 4 个 CFG。没有执行游戏 JS，也未验证布局像素或脚本行为。

| 本地检查 | 观察 | 对方案的影响 |
| --- | --- | --- |
| 34 个 HUD 布局 | 3 个直接引入 JS，另 4 个有事件或内联脚本线索。共出现 61 种 CSGO 或 CCSGO 前缀标签 | 优先逐个叶子面板，避免第一天就加载整个 hud.xml |
| 血甲与武器面板 | 直接引用 7 个图片路径，全部匹配 VPK。没有直接引入 JS | 可验证原版布局、图标、文字和真实状态更新 |
| 全部脚本 | 按对象名和方法名静态去重，约 32 个 API 对象、671 个方法 | 统计含未执行分支，也可能漏掉动态调用。不要按此数排工期 |
| 样式引用 | 两个 tooltip 的样式引用在此包中未精确匹配 | 单独报告缺项，检查其他搜索路径，避免整页加载失败 |
| 图片 | VPK 的 materials/panorama/images 下有 970 个 PNG、814 个 SVG、109 个 VTF | 按需读取。雷达引用 C4_sml.png，索引中为 c4_sml.png |

普通 XML 解析通过不能证明自定义控件可用。直接引入 JS 的数量也无法反映嵌套布局、原生事件和 JS 动态创建的组件。不要把没有直接脚本的 27 个 HUD 文件视为已兼容。

## 实施顺序与验收

### 1. 先让两个真实面板可替换

1. 给 `hudhealtharmor.xml` 和 `hudweaponpanel.xml` 分别建立依赖清单。规范化包内的斜杠和资源别名，按精确路径优先、唯一的大小写折叠结果次之。歧义和越界路径报错。读取时保留原始文件，生成物按包摘要、依赖内容和转换器版本缓存。
2. 用结构化解析器处理 XML 和 CSS。保留元素 ID、类、顺序和层级。普通 Panel 映射成容器，Label 映射成文本绑定，Image 走图集，ProgressBar 由自定义元素或裁剪几何实现。单独处理 `flow-children`、水平垂直对齐、`wash-color`、坐标及缩放。未支持的属性按文件和选择器登记。
3. [当前文件接口](../Kisak-Strike/rocketui/rocketfilesystem.cpp) 会加上 `rocketui/` 前缀，[纹理加载器](../Kisak-Strike/rocketui/rocketrenderGL.cpp) 只接受非压缩 24/32 位 TGA。首版可把 SVG 按目标像素密度栅格化，并将其和 PNG 缓存为 TGA，先避免更换渲染器。按需加载字体，参考 [现有 VFONT 读取](../Kisak-Strike/vguimatsurface/MatSystemSurface.cpp) 和 [RmlUi 字体注册](../Kisak-Strike/rocketui/rocketuiimpl.cpp)。验证中文、数字宽度和缺字回退。
4. 在 [RkHudInfoBar](../Kisak-Strike/game/client/cstrike15/RocketUI/rkhud_infobar.cpp) 使用同一份玩家快照驱动两块 UI。将 `{s:health}` 和 `{s:armor}` 对应到 `hp`、`armor`，弹药对应 `ammo`、`ammo_reserve`。补齐头盔、道具、武器切换和观战目标变化。只给变化的字段设置脏标志，动画继续由 UI 时钟推进。参考 [RmlUi 数据绑定](https://mikke89.github.io/RmlUiDoc/pages/data_bindings.html) 和 [自定义元素](https://mikke89.github.io/RmlUiDoc/pages/cpp_manual/custom_elements.html)。
5. 现有 `hud_infobar.rml` 同时绘制多种信息。先拆分旧面板可见区域，避免新旧血甲叠画或切换后丢失装备信息。在新面板资源和绑定都就绪后切换。失败只恢复对应区域，热重载和切图时清理事件和纹理。

验收覆盖受伤、护甲变化、换弹、切枪、死亡、观战、换队、切图与 UI 重载。至少对照 1280×800、1920×1080 和 4∶3 三种比例。像素级还原需要同版本、相同 HUD 缩放和安全区的原版截图作为基准。

### 2. 比分、击杀提示和雷达

复用 [计时器](../Kisak-Strike/game/client/cstrike15/RocketUI/rkhud_roundtimer.cpp) 和 [击杀事件](../Kisak-Strike/game/client/cstrike15/RocketUI/rkhud_killfeed.cpp)。雷达单独交付。加载 地图参数（`game/csgo/resource/overviews/de_dust2.txt`） 及对应 DDS，并让底图与玩家标记共享平移、缩放、旋转和裁剪。实测 Dust II 底图为 DXT1，高层图为 DXT5。圆形雷达先用同一圆盘网格和坐标变换，保留现有游戏的可见性规则。[RmlUi 渲染接口](https://mikke89.github.io/RmlUiDoc/pages/cpp_manual/interfaces/render.html) 说明复杂裁剪需要额外的遮罩支持。

### 3. 购买轮盘和计分板

从 [已有购买逻辑](../Kisak-Strike/game/client/cstrike15/RocketUI/rkhud_buymenu.cpp) 复用价格、队伍、购买资格和时间。先在 C++ 中实现扇区选择、键鼠导航、关闭和游戏输入恢复。对局逻辑继续判定购买是否合法。角色预览和库存展示独立验收。

先在单个页面验证脚本兼容。只为确实调用的 `$`、面板查找、样式类、事件、定时器与游戏查询提供接口。用可失效的句柄表示原生对象，页面销毁时取消定时器和订阅。macOS 优先评估 [JavaScriptCore 的 JSExport](https://developer.apple.com/documentation/javascriptcore/jsexport)，跨平台或需要运行时内存和中断控制时，再考虑 [QuickJS](https://bellard.org/quickjs/quickjs.html)。计分板须覆盖本地对局、断线、观战和排序。

### 4. 主菜单

优先离线开局、地图选择、设置、暂停和返回。Steam、库存、在线大厅等按真实服务可用性开放。独立评估人物预览、背景模糊和视频，不让它们成为 HUD 的前置依赖。

## 版本与性能决策

[本地 RmlUi](../Kisak-Strike/thirdparty/RmlUi/CMakeLists.txt) 是 4.0-dev，[显示属性](../Kisak-Strike/thirdparty/RmlUi/Source/Core/StyleSheetSpecification.cpp) 没有 flex。上游 [4.3 增加 Flexbox](https://github.com/mikke89/RmlUi/releases/tag/4.3)，[6.3 增加自定义 RCSS 属性和变量](https://github.com/mikke89/RmlUi/releases/tag/6.3)。[6.x 的渲染接口改动](https://github.com/mikke89/RmlUi/blob/master/changelog.md)有兼容适配器，但它不会自动补齐 Metal 的模糊、遮罩和合成。

先沿用 4.0-dev 跑通血甲。在扩展到购买菜单前，用独立分支对照固定版本 6.3。若复杂布局已需多套手写坐标且新版能明显减少转换规则，才合并升级。[公共 RocketUI 接口](../Kisak-Strike/public/rocketui/rocketui.h) 直接暴露 RmlUi 的 C++ 类型，升级时须一起重编依赖模块并回归已有 UI，避免只换动态库。

建议在同一二进制中增加按面板选择的实验开关，保留现有 UI 默认值。用 [Dust II 基准](../scripts/benchmark_dust2.py) 交替测旧版和新版，控制分辨率、Bot、视角、ProMotion、VSync 和异步 Present 状态，每组至少三轮取中位数。额外回放受伤、开火和换弹，截图放在计时段外。分别报告引擎 FPS、Metal 上屏回调、P99 帧时间、UI 更新和编码耗时。首版建议以平均 FPS 回退不超过 5% 且 P99 增幅不超过 1 ms 为合并目标，超标先定位布局重算、纹理上传和脚本调用。这些是拟定的验收指标，尚未实测。

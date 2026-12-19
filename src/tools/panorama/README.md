# CS:GO Legacy 本地界面

macOS ARM64 客户端支持直接读取本机 2023 年 Legacy 包的 XML、CSS 和 JS。在游戏窗口中，WebKit 负责脚本、布局和输入，WebGL 2 负责骨骼和材质。客户端把离线对局数据传给页面。其余对局 HUD 仍走 RocketUI。游戏运行时不需要 Python。

本机 `steam.inf` 记录的补丁版本是 **1.38.8.1**，构建日期是 **2023-10-12**。资源目录名中保留了旧的版本号。详见[画面对照和已知差异](REFERENCE.md)。

## 安装和更新

在 MacStrike 的 `src/` 目录下运行。以下命令假定已配置客户端构建目录，游戏已挂载在同级的 `game` 目录中，并且有可用的 Python 3.9 或更高版本。

```sh
python3 -m venv build-client-arm64/pano-tools
PY=build-client-arm64/pano-tools/bin/python
"$PY" -m pip install -r tools/panorama/requirements.txt
"$PY" tools/panorama/build_hud.py ../game/csgo --verify-all
"$PY" tools/panorama/build_runtime.py ../game/csgo
ninja -C build-client-arm64 rocketui_client client_client
tools/panorama/play.command
```

`play.command` 默认进入简体中文离线主菜单。用 `tools/panorama/play.command --match de_dust2 10` 或 `../scripts/play_csgo.sh de_dust2 10` 直接进图，控制台执行 `disconnect` 返回主菜单。两个入口都保留配置中的控制台开关和准星样式。

两个入口默认采用 Metal 无边框桌面全屏，按 1280×800 渲染，关闭游戏垂直同步并通过 `CAMetalDisplayLink` 请求 120 Hz。系统刷新率保持不变，显示器沿用 SDL 的选择。macOS 14 以下会回退到异步预取。[play_promotion.command](play_promotion.command) 仍可用。

要使用原来的窗口模式，运行 `tools/panorama/play.command -windowed` 或 `../scripts/play_csgo.sh de_dust2 10 -metal -windowed`。启动参数在下次启动时生效。详见 [Metal 实测与复验步骤](../../tometal/README.md#display-linked-presentation-on-macos-14-and-later)。

`build_runtime.py` 将本地资源写到 `../game/csgo/rocketui/legacy/`。本机缓存约 282 MiB。更新资源包或安装地图后重新运行构建。只改运行环境脚本时可加 `--host-only`。构建过程不联网。可另行执行以下命令，从 Steam 公开接口缓存 2023 年 8 月两条新闻，供首页原脚本读取。

```sh
"$PY" tools/panorama/news.py ../game/csgo/rocketui/legacy
```

游戏会执行本地 `code.pbin` 中的脚本。只在信任安装来源时运行。原始资源、生成的缓存、截图和账号信息均不提交到仓库。

## 原始布局和脚本

- 主菜单执行 `mainmenu.js`，启动人物预览、侧栏、新闻和离线服务提示。首次打开首页时按回车或点击确定关闭 Legacy 提示。主菜单的“开始游戏”打开 `mainmenu_play.xml`，`mainmenu_play.js` 从本机模式表选择可用地图和机器人难度。
- 观战页从本机 `scripts/items/items_game.txt` 读取历届特级锦标赛名次和冠军名单。滚动浏览卡片，悬停查看选手，点击查看对应赛事。无在线比赛源时显示原版空列表提示。
- 加载页执行 `loadingscreen.js`，读取地图概览 DDS、出生点和包点。出现“继续”后点击或按回车进入选队。
- 选队执行 `teamselectmenu.js`。可点击或按 1 / 2 选择阵营。悬停由 `characteranims.js` 切换人物动作。页面打开时每 250 毫秒检查名单，有变化时才更新头像、名称和人数。
- 购买页用 `Radial_SixSlot`、`CategoryWedge` 和 `ItemWedge` 三个原版片段。客户端提供武器、金额、按键和剩余时间。脚本 `buymenu.js` 驱动预览。悬停或按上下键查看分类与武器详情，回车确认。金额不足时显示差额。按 Esc 返回上层，再按 Esc 关闭。
- 在对局里按 Esc 触发原版暂停事件。暂停栏以打开时捕获的一帧画面为背景，设置入口、首页齿轮与 `rocket_settings` 共用同一份 Panorama 设置页。按 Esc 或点继续游戏返回对局。切换阵营和断开连接走本机引擎。离线投票和在线服务仍有限制。
- 视频页支持调整阴影、模型与纹理、特效、着色器、多核渲染、纹理过滤、MSAA 和亮度。保留原有的跳过纹理层级和显示帧率两项。点“应用更改”才写入这十项，放弃更改会清除暂存值。背景和 HUD 边缘位置单独生效。调整 HUD 边缘时，原版弹窗实时预览安全区，对局画面保持静止，恢复游戏后看到新位置。
- 设置页执行原脚本。可调数值限于 `source_panorama.cpp` 已接入且本机引擎已注册的变量。可切换已安装地图的静态背景。分辨率、画幅和窗口模式只显示当前值。手柄页使用本机摇杆接口。支持中文搜索、分区跳转、滑块和数值输入。游戏和音频页的重置按钮只影响当前页已接入的选项。键位只读，横线表示未绑定。缺少引擎支持的空行会从菜单和搜索结果中隐藏。每次打开设置时都从引擎刷新数值和键位。准星预览支持颜色、线条、轮廓、中心点和透明度，悬停模拟动态扩散。

## 局内计分板

按住 Tab 查看计分板。表头列顺序和宽度取自本地 `scoreboard.xml` 与 `scoreboard.css`，双方比分和存活人数在左侧。金钱、炸弹和拆弹器状态只对同队显示。竞技模式会显示双方的连败补偿。计分板按窗口尺寸居中，单独调整 HUD 比例不会改变其大小。

“游戏设置 → 雷达 / 平板 → 打开计分板时显示方形雷达”对应 `cl_radar_square_with_scoreboard`。启用时按住 Tab 可查看北向朝上的全图，松开恢复局部雷达。关闭时保留圆形雷达。

## RocketUI 覆盖范围

| 区域 | 已接入的内容 |
| --- | --- |
| 离线游戏 | 本地地图选择、加载、选队、暂停、视频和部分 HUD 设置 |
| 对局 | 血量与护甲、弹药、装备栏、金钱、购买区、购买轮盘、雷达与楼层切换 |
| 信息 | 聊天、无线电、队伍人数、时钟、击杀通知、准星目标、受伤方向、提示 |
| 回合 | 目标状态、操作进度、观察对象、死亡镜头提示、胜利与 MVP、记分板、最终比分 |
| 状态 | 语音活动、投票事件、超时提示、Demo 时间与播放速度 |

本机的 `build_hud.py` 在 `../game/csgo/rocketui/panorama/` 生成 29 份面板文档，使用 28 份原始布局。脚本不会再生成第二份设置表单。关闭 Panorama 时，原有 RocketUI 使用游戏自带的 `panel_options.rml` 回退。主菜单和暂停菜单共享原始布局。当前缓存约占 150 MiB，含 104 个装备图标和单独处理朝向的武器栏图标。地图菜单按本机安装情况列出最多八张带预览图的地图。购买选项和价格由当前游戏提供。雷达使用本地地图概览和客户端可见的玩家信息。

`catalog.json` 记录原始资源的来源、校验值、可识别的引用和已适配面板。当前安装索引了 2,723 项，其中包括 302 个 XML、213 个 CSS、207 个 JS、4 个配置文件、1,783 个打包图像、181 个独立图像和 33 个字体文件。可用 `--verify-all` 检查打包图像的 CRC。面板各自的 VDF 清单用于加载前检查文档和图片长度。缺少文件时，已有界面保留旧版显示，新增元素可能隐藏。修复文件后重载或重启。

`catalog.json` 中的 `script_apis` 按接口名、方法名列出引用它的 JS 文件。本机 160 份脚本出现过形如 `InventoryAPI.Method(...)` 的直接调用，涉及 32 组接口、671 种方法。这里统计的是文本匹配结果，可能包含注释，也会漏掉动态调用。可以用它定位移植某个页面所需的接口。

RocketUI 转换路径不会执行 JS。原版文件路径能执行所选页面的脚本，但仅支持已实现的原生接口。两条路径都不提供 Steam 库存、商城、好友大厅、官方匹配与 Game Coordinator 服务。Demo 面板提供状态显示，播放仍由引擎控制。

## 控制台与回退

| 命令 | 效果 |
| --- | --- |
| `cl_panorama_source 1` | 默认使用 WebKit 运行已接入的原版菜单，需要本地缓存且 HUD 模式为 4 |
| `cl_panorama_source 0` | 下次打开页面时使用现有 RocketUI 路径 |
| `pano_snapshot` | 将当前原始页面存为 `screenshots/source_<页面>.tiff`，引擎的 `jpeg` 只能截取 Metal 层 |
| `pano_activate <id>` | 测试页面中心命中和原始点击回调 |
| `pano_key <键名>` | 测试当前页面的按键绑定，例如 `pano_key key_enter` |
| `rocket_hud_panorama 4` | 默认启用全部可用面板 |
| `rocket_hud_panorama 0` | 使用原有 RocketUI |
| `rocket_hud_panorama 1`、`2`、`3` | 分别只启用血甲、只启用弹药、同时启用两者 |
| `rocket_reload` | 重载当前界面上下文 |
| `rocket_hud_panorama_scale 1` | 调整 HUD 缩放，范围 0.5 到 1.5 |
| `cl_hud_healthammo_style 1` | 精简血甲和弹药，设为 0 恢复 |
| `cl_hud_color 0`、`cl_hud_background_alpha 0.5` | 调整颜色与背景透明度 |
| `hud_scaling 0.85` | 将原始 1080p 尺寸乘以当前高度比例和 HUD 比例 |
| `safezonex 1`、`safezoney 1` | HUD 安全区的宽高比例，范围 0.85 到 1。屏幕中央的准星保持不动 |
| `cl_hud_playercount_pos 1` | 将队伍计分板移到底部，0 为顶部 |
| `cl_hud_playercount_showcount 1` | 用人数代替队员图标 |
| `cl_radar_rotate 1`、`cl_radar_always_centered 1` | 控制雷达旋转与玩家居中 |
| `cl_radar_scale 0.7`、`cl_hud_radar_scale 1` | 调整地图缩放与雷达尺寸 |
| `rocket_settings` | 开关设置页 |
| `buymenu`、`rocket_buy_slot 4`、`rocket_buy_slot 1` | 在购买区依次打开购买菜单、选择步枪、购买列表第一项 |
| `radio1`、`radio2`、`radio3` | 打开对应无线电菜单，按数字键发送 |

两个 `rocket_hud_panorama` 系列变量只影响本次进程。大部分 HUD 可即时切换，聊天、购买和菜单在创建文档时选择版本。切换后可执行 `rocket_reload`。要从启动起使用旧版，在启动命令末尾加 `+rocket_hud_panorama 0`。

## 原始资源与实机测试

```sh
PY=build-client-arm64/pano-tools/bin/python
CSGO_DIR=../game/csgo "$PY" -m unittest discover -s tools/panorama -p 'test_*.py' -v
"$PY" tools/panorama/test_client.py ../game build-client-arm64/source-e2e --source
"$PY" tools/panorama/gallery.py build-client-arm64/source-e2e ../game/csgo/screenshots/source_ui_review
```

第一项逐份核对代码归档、概览图与模型骨骼数据。第二项在隔离副本中从首页点入 Mirage，确认加载和入队，再购买步枪，检查暂停菜单、局内设置、控制台和返回首页。它会验证打开局内设置不会改写引擎参数，关闭时输入会返回上一级。第三项把实机截图复制到本机截图目录，优先显示计分板、选边、局内设置和不同缩放下的 HUD。打开 `index.html` 查看。加上 `--before ../game/csgo/screenshots/source_ui` 可以切换历史截图，支持对比旧弹窗和新设置页。测试需要已挂载 `de_mirage`，并使用客户端的 `pano_activate` 和 `pano_key`。自动测试不覆盖手动物理输入或线上服务。

还可用本机 Chrome 和 Playwright Core 复验启动提示、离线入口、赛事详情返回、输入框、重置确认、中文搜索、模式切换、三种画幅和购买轮盘。以下测试只向本地模拟接口发送事件，不会保存游戏设置。

```sh
npm install --prefix build-client-arm64/native-pano playwright-core
NODE_PATH="$PWD/build-client-arm64/native-pano/node_modules" node tools/panorama/test_host.cjs ../game/csgo/rocketui/legacy
```

## 设置回归测试

```sh
build-client-arm64/pano-tools/bin/python tools/panorama/test_settings.py ../game build-client-arm64/settings-e2e
```

在临时游戏副本里启动两次客户端。第一轮对照菜单和引擎读数，逐项修改可写控件。第二轮核对重启后的值，确认游戏和音频页的重置范围，再测滑块上下限和下拉框每个选项。最后只在副本中重新分配测试键位，重新打开设置核对 52 个键鼠动作和 25 个手柄动作。视频页分别检查 HUD 边缘设置、未应用的草稿和应用后的引擎读数。结果保存在输出目录的 `result.json`、两份日志和两张准星截图中。

本机测试覆盖 63 个普通数值、1 个背景、2 个 HUD 安全区数值和 12 个须应用的视频页参数。引擎未注册 `voice_positional`、`snd_dzmusic_volume`、`snd_mute_mvp_music_live_players` 和 `snd_mvp_volume`。重启复测覆盖 64 个普通设置及背景选项，另检查纹理流送开关是否保存。其余视频参数只核对当次读数。测试使用静音模式和脚本事件，未验证实际声音、实体手柄或通过界面改键。

## RocketUI 回归测试

```sh
PY=build-client-arm64/pano-tools/bin/python
CSGO_DIR=../game/csgo "$PY" tools/panorama/test_hud.py -v
"$PY" tools/panorama/test_client.py ../game build-client-arm64/pano-e2e
```

第一条测试命令检查归档读取、路径、校验值、渐变、全部文档及清单、图像格式和二次构建的缓存复用。不设置 `CSGO_DIR` 时只运行独立单元测试。

第二条测试命令会在 macOS 上用 `cp -Rc` 创建临时游戏副本，将配置和截图目录隔离。输出目录须在游戏树外。它用独立端口和一次性控制台口令启动 1280×800 的 Metal 客户端，进入 Dust II 练习赛、购买武器、查看界面、切换模式、重载两次、结算并退出。测试关闭声音，在副本中开启本地测试命令。测试结束后删除临时副本，保留两份日志和 13 张 JPEG。

在第二条命令末尾加 `--demo` 可额外录制并回放一段普通本地 Demo。脚本会比较暂停前后的播放 tick，检查半速恢复后 tick 是否推进，并保存两张额外的截图。

自动检查包括连入本地对局、Bot 数量、命令是否可用、截图尺寸及非空内容、重载次数、缓存回退及客户端退出状态。还需查看截图确认视觉细节。语音、投票、拆包、死亡镜头和网络超时等条件需要另行触发。测帧时固定地图、视角、分辨率、Bot 数量和呈现模式，交替切换 0 与 4。客户端渲染帧率和屏幕刷新率应分开记录。

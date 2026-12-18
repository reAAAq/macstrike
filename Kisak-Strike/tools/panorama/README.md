# CS:GO Legacy 本地界面

macOS ARM64 客户端默认启用本地界面。生成工具读取已安装的 Legacy 资源，按面板转换为 RocketUI 能加载的 RML、内联样式、字体和 TGA。客户端通过 C++ 将游戏事件、玩家数据和控制台变量绑定到界面。游戏进程不需要 Python。

## 安装和更新

从 Kisak-Strike 仓库根目录运行。以下命令假定已配置客户端构建目录，游戏已挂载在同级的 `game` 目录中，并且有可用的 Python 3.9 或更高版本。

```sh
python3 -m venv build-client-arm64/pano-tools
PY=build-client-arm64/pano-tools/bin/python
"$PY" -m pip install -r tools/panorama/requirements.txt
"$PY" tools/panorama/build_hud.py ../game/csgo --verify-all
ninja -C build-client-arm64 rocketui_client client_client
../scripts/play_csgo.sh de_dust2 10 -metal -metal_async_present +fps_max 0
```

客户端需要重新启动才能加载新动态库。启动脚本会直接进入地图，执行 `disconnect` 可以打开本地地图菜单。启动时加 `-language schinese` 可选用简体中文。部分自定义控件仍显示英文。

资源包、地图或转换脚本改变后，重新执行生成命令并重启游戏。生成器仅写入 `../game/csgo/rocketui/panorama/`，相同内容会复用缓存。它保留原来的 VPK、code.pbin、字体和 RocketUI 文档。仓库只跟踪源码和测试，无需提交本机资源或缓存。

## 覆盖范围

| 区域 | 已接入的内容 |
| --- | --- |
| 离线游戏 | 本地地图选择、加载、选队、暂停、视频和部分 HUD 设置 |
| 对局 | 血量与护甲、弹药、装备栏、金钱、购买区、购买轮盘、雷达与楼层切换 |
| 信息 | 聊天、无线电、队伍人数、时钟、击杀通知、准星目标、受伤方向、提示 |
| 回合 | 目标状态、操作进度、观察对象、死亡镜头提示、胜利与 MVP、记分板、最终比分 |
| 状态 | 语音活动、投票事件、超时提示、Demo 时间与播放速度 |

本机 1.38.7.9 资源生成 30 份面板文档，使用 29 份原始布局。主菜单和暂停菜单共享原始布局。当前缓存约占 138 MiB，含 104 个装备图标。地图菜单按本机安装情况列出最多八张带预览图的地图。购买选项和价格由当前游戏提供。雷达使用本地地图概览和客户端可见的玩家信息。

`catalog.json` 记录原始资源的来源、校验值、可识别的引用和已适配面板。当前安装索引了 2,723 项，其中包括 302 个 XML、213 个 CSS、207 个 JS、4 个配置文件、1,783 个打包图像、181 个独立图像和 33 个字体文件。可用 `--verify-all` 检查打包图像的 CRC。面板各自的 VDF 清单用于加载前检查文档和图片长度。缺少文件时，已有界面保留旧版显示，新增元素可能隐藏。修复文件后重载或重启。

`catalog.json` 中的 `script_apis` 按接口名、方法名列出引用它的 JS 文件。本机 160 份脚本出现过形如 `InventoryAPI.Method(...)` 的直接调用，涉及 32 组接口、671 种方法。这里统计的是文本匹配结果，可能包含注释，也会漏掉动态调用。可以用它定位移植某个页面所需的接口。

转换器按面板读取原版布局节点、选定样式和图像。布局、动画、交互和数据绑定需要逐项适配。索引的 JS 不会执行，客户端缺少完整的 Panorama 原生控件和脚本接口。当前没有实现 Steam 库存、商城、好友大厅、官方匹配与 Game Coordinator 服务。Demo 面板提供状态显示，播放仍由引擎控制。

## 控制台与回退

| 命令 | 效果 |
| --- | --- |
| `rocket_hud_panorama 4` | 默认启用全部可用面板 |
| `rocket_hud_panorama 0` | 使用原有 RocketUI |
| `rocket_hud_panorama 1`、`2`、`3` | 分别只启用血甲、只启用弹药、同时启用两者 |
| `rocket_reload` | 重载当前界面上下文 |
| `rocket_hud_panorama_scale 1` | 调整 HUD 缩放，范围 0.5 到 1.5 |
| `cl_hud_healthammo_style 1` | 精简血甲和弹药，设为 0 恢复 |
| `cl_hud_color 0`、`cl_hud_background_alpha 0.5` | 调整颜色与背景透明度 |
| `cl_hud_playercount_showcount 1` | 用人数代替队员图标 |
| `cl_radar_rotate 1`、`cl_radar_always_centered 1` | 控制雷达旋转与玩家居中 |
| `cl_radar_scale 0.7`、`cl_hud_radar_scale 1` | 调整地图缩放与雷达尺寸 |
| `rocket_settings` | 开关设置页 |
| `buymenu`、`rocket_buy_slot 4`、`rocket_buy_slot 1` | 在购买区依次打开购买菜单、选择步枪、购买列表第一项 |
| `radio1`、`radio2`、`radio3` | 打开对应无线电菜单，按数字键发送 |

两个 `rocket_hud_panorama` 系列变量只影响本次进程。大部分 HUD 可即时切换，聊天、购买和菜单在创建文档时选择版本。切换后可执行 `rocket_reload`。要从启动起使用旧版，在启动命令末尾加 `+rocket_hud_panorama 0`。

## 验证

```sh
PY=build-client-arm64/pano-tools/bin/python
CSGO_DIR=../game/csgo "$PY" tools/panorama/test_hud.py -v
"$PY" tools/panorama/test_client.py ../game build-client-arm64/pano-e2e
```

第一条测试命令检查归档读取、路径、校验值、渐变、全部文档及清单、图像格式和二次构建的缓存复用。不设置 `CSGO_DIR` 时只运行独立单元测试。

第二条测试命令会在 macOS 上用 `cp -Rc` 创建临时游戏副本，将配置和截图目录隔离。输出目录须在游戏树外。它用独立端口和一次性控制台口令启动 1280×800 的 Metal 客户端，进入 Dust II 练习赛、购买武器、查看界面、切换模式、重载两次、结算并退出。测试关闭声音，在副本中开启本地测试命令。测试结束后删除临时副本，保留两份日志和 13 张 JPEG。

在第二条命令末尾加 `--demo` 可额外录制并回放一段普通本地 Demo。脚本会比较暂停前后的播放 tick，检查半速恢复后 tick 是否推进，并保存两张额外的截图。

自动检查包括连入本地对局、Bot 数量、命令是否可用、截图尺寸及非空内容、重载次数、缓存回退及客户端退出状态。还需查看截图确认视觉细节。语音、投票、拆包、死亡镜头和网络超时等条件需要另行触发。测帧时固定地图、视角、分辨率、Bot 数量和呈现模式，交替切换 0 与 4。客户端渲染帧率和屏幕刷新率应分开记录。

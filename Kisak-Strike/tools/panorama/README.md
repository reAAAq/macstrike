# CS:GO Legacy 下方 HUD

这两个可选面板使用本机 1.38.7.9 的 Panorama 布局、样式、字体和 VPK 图片。转换器把血甲、弹药用到的布局规则展开为 RocketUI 4 能加载的 RML、内联 RCSS、未压缩 TGA 和每个面板的 VDF 文件清单。客户端从 C++ 绑定数值，游戏进程不需要 Python、浏览器或 JS 引擎。

## 安装

在本仓库根目录执行。需要 Python 3.9 或更高版本，已配置的 macOS ARM64 客户端构建目录，以及挂载好的本地游戏资源。

```sh
python3 -m venv build-client-arm64/pano-tools
PY=build-client-arm64/pano-tools/bin/python
"$PY" -m pip install -r tools/panorama/requirements.txt
"$PY" tools/panorama/build_hud.py ../game/csgo
ninja -C build-client-arm64 rocketui_client client_client
../scripts/play_csgo.sh de_dust2 10 -metal -metal_async_present +rocket_hud_panorama 3
```

转换只写入 `../game/csgo/rocketui/panorama/`。不修改 VPK、code.pbin、原有 RML 或原始字体。资源包或转换器更新后重新生成缓存，重启游戏即可使用新纹理和字体。另一个安装目录可以替换命令里的 `../game/csgo`。只有生成工具和测试需要 Python 依赖。

## 控制台

| 命令 | 效果 |
| --- | --- |
| `rocket_hud_panorama 0` | 全部恢复原有 RocketUI，默认值 |
| `rocket_hud_panorama 1` | 仅替换左下角血量和护甲 |
| `rocket_hud_panorama 2` | 仅替换右下角弹药和拆弹器 |
| `rocket_hud_panorama 3` | 开启两块面板 |
| `rocket_hud_panorama_scale 1` | 按当前窗口高度缩放，允许 0.5 到 1.5 |
| `cl_hud_healthammo_style 1` | 精简模式，设为 0 恢复进度条和弹药图标 |
| `cl_hud_color 0` | 使用原版色表，范围 0 到 11 |
| `cl_hud_background_alpha 0.5` | 调节背景透明度 |

两个实验开关只影响本次进程。缓存缺少文件清单、RML 或图片，或文件大小与清单不符时，对应区域保留原有 UI。补齐缓存后先关再开该面板。缺少可用的 Stratum2 Bold 时回退到 Lato。保留旧版 `hud_infobar.rml` 里的 HP、AP 和 current_ammo 标识，客户端用它们定位要隐藏的旧列。

## 验证

```sh
CSGO_DIR=../game/csgo build-client-arm64/pano-tools/bin/python tools/panorama/test_hud.py -v
```

不传 CSGO_DIR 时仅运行无游戏资源的单元测试。完整测试在临时目录生成两块面板，核对数据模型、标识、图像、缓存复用和 CRC。手动回归时用相同地图、视角、分辨率、Bot 数量和呈现模式交替切换 0 和 3，待切换完成后再计时。

- 受伤、低血量、头盔和重甲应反映当前玩家或观战目标。切换精简模式不应留下进度条。
- 切枪、开火、换弹、切刀时检查弹匣、备弹和图标。切刀应隐藏弹药，装备文字仍在。
- 执行 `rocket_reload`、切图和切换 `cl_drawhud`，确认没有重叠、失焦或数值残留。
- 仅在副本里移走一张血甲图片，关闭后重新开启两块面板，确认弹药仍可独立加载。

首版只转换这两块面板用到的控件。武器选择列表仍用原有装备文字。击杀计数、StatTrak、手柄提示、主菜单和其他 Panorama 页面不在本次范围内。弹壳轨迹、阴影与部分间距按当前渲染器适配。

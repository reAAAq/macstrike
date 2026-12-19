# CS:GO Legacy 界面核对

## 版本和证据

当前安装的 `csgo/steam.inf` 记录了 `PatchVersion=1.38.8.1`、`SourceRevision=8413246` 和 `VersionDate=Oct 12 2023`。资源目录名中的 1.38.7.9 已经过时。这里按这份 2023 年 10 月 Legacy 安装核对，不能用它证明停服前某一天每个账号看到的内容。

[Insights 的主菜单画面](https://insights.gg/ja/blog-ja/how-to-record-cs-go-gameplay)包含 2023 年 8 月的两条新闻、左侧竖排导航、右侧人物和好友栏。文章发布较晚，截图没有给出精确的客户端构建号。新闻日期和标题另用 [Steam 公告存档](https://store.steampowered.com/news/posts/?appids=730&feed=steam_community_announcements&enddate=1693524157) 核对。选队、购买的早期公开截图只用于比对控件位置和分组。

本机 ARM64 客户端在游戏窗口里用 WebKit 解释原布局、转换样式并运行脚本，用 WebGL 2 画人物和武器。没有加载 Valve 的闭源 Panorama 运行库。以下核对区分源文件、运行时行为和最终画面。原始文件内容相同只说明读取完整，无法保证布局、光照、字体、交互和服务全部一致。

## 截图与视频索引

[2023 年 10 月 9 日的 Legacy 分支报道](https://www.hltv.org/news/37221/csgo-remains-available-on-steam-in-frozen-build)和[当月的 Steam 安装指南](https://steamcommunity.com/sharedfiles/filedetails/?id=3049320090)可用于区分冻结版与 CS2。网上的“2023”也可能指切换前的在线版本。遇到冲突时，使用本机 10 月 12 日包中的布局、翻译和离线状态。

| 核对范围 | 公开材料 | 如何使用 |
| --- | --- | --- |
| 首页、选图 | [界面图集](https://interfaceingame.com/games/counter-strike-global-offensive/)、[主菜单](https://interfaceingame.com/screenshots/counter-strike-global-offensive-main-menu/)、[地图选择](https://interfaceingame.com/screenshots/counter-strike-global-offensive-choose-map/) | 查看了导航和卡片分组。图中有较早的活动内容，不用来确定十月新闻或服务状态。 |
| 加载、选队、阵亡 | [Dust II](https://interfaceingame.com/screenshots/counter-strike-global-offensive-dust-2/)、[选队短片](https://interfaceingame.com/screenshots/counter-strike-global-offensive-select-team/)、[死亡镜头短片](https://interfaceingame.com/screenshots/counter-strike-global-offensive-kill-cam/) | 看了两段短片的名单、计时和 HUD 变化。旧选队画面有居中名单，本机脚本把名单放在两侧。没有据此更改名单位置。 |
| 购买 | [轮盘](https://interfaceingame.com/screenshots/counter-strike-global-offensive-buy-menu/)、[武器详情](https://interfaceingame.com/screenshots/counter-strike-global-offensive-buy-weapon-2/) | 检查分类、价格、人物、提示与底栏是否互相遮挡。物品属性和价格以本机游戏数据为准。 |
| 设置 | [2023 年设置指南](https://steamcommunity.com/sharedfiles/filedetails/?id=2953900040)、[游戏设置](https://interfaceingame.com/screenshots/counter-strike-global-offensive-game-settings/)、[键盘与鼠标](https://interfaceingame.com/screenshots/counter-strike-global-offensive-keyboard-and-mouse/) | 参考分区、选项排列及行高。用户的键位和数值从引擎读取。 |
| Legacy 时期视频 | [9 月 28 日](https://www.youtube.com/watch?v=T3jomwTCh6Y)、[10 月 10 日](https://www.youtube.com/watch?v=LsO7wBxwZuk)、[10 月 14 日](https://www.youtube.com/watch?v=tuqAmg6aAvk) | 只核实了公开标题和时间。播放器要求登录，未用视频帧推断版本、尺寸或动画时长。 |

没有找到能同时确认构建号、语言、画幅和全套交互的末版公开录像。外部资料只作核对线索。图集的“修改前”和“修改后”均为本机客户端截图。

## 画面和内容

| 实机截图 | 核对依据 | 结果与差异 |
| --- | --- | --- |
| `source_mainmenu.png` | 上述主菜单画面、`mainmenu.xml`、`mainmenu.js` | 左侧导航、新闻区、右侧账号栏和人物预览可见。参考图中的背景、武器和人物与账号及场景选择有关。当前未安装背景 WebM，显示本地 Dust II 的 1080p 静态图和持步枪的 SAS。 |
| 首页新闻和活动、`source_news.png` | `mainmenu_news.js`、[8 月 31 日公告](https://store.steampowered.com/news/app/730/view/5141476355659151610)、[8 月 3 日公告](https://store.steampowered.com/news/app/730/view/5124585319849773926) | 读取缓存的英文标题、日期和首段。顺序为 Your Time is Now、A Level Playing Field。缩略图沿用脚本的后备图。没有还原线上巴黎赛事促销、个人库存或好友数据。离线提示使用中文，点击新闻可阅读缓存摘要并按 Esc 返回。 |
| `source_quit.png`、`source_settings.png` | 原确认框与 `layout/settings/settings.xml` | 确认框可取消，设置可用 Esc 退出。滑块可直接输入数值，Esc 取消，回车提交。可用中文搜索“雷达”并跳至对应分区。游戏和音频页可分别重置已接入的数值。 |
| `source_audio.png`、`source_keyboard.png` | 音频布局、键位行布局和引擎查询 | 音量以百分比显示。读到本次测试配置中 52 个动作的 38 个绑定，键位只读。未绑定动作和未接入的设置以横线显示。 |
| `source_play.png` | `mainmenu_play.xml`、`mainmenu_play.js`、本地 `gamemodes.txt` | 机器人练习、模式标签、可用地图卡片和开始按钮。实测选中 Mirage，实际启动了对应地图。没有联网匹配。 |
| `source_loadingscreen.png` | `loadingscreen.js`、地图概览 DDS 和坐标数据 | 地图名、模式、CT / T 出生点、A / B 点、进度条和继续操作。 |
| `source_teamselectmenu.png` | [Valve 问题跟踪页中的选队截图](https://github.com/ValveSoftware/csgo-osx-linux/issues/2643)、`teamselectmenu.js` | 左 T 右 CT，双方名单、人数、计时器和 3D 人物可见。实测双方各 5 个机器人，选择 CT 成功。人物光照与原引擎有差别。 |
| `source_buymenu.png`、`source_rifles.png` | [Steam 社区轮盘截图](https://steamcommunity.com/sharedfiles/filedetails/?id=2616953977)、`buymenu.xml` 和 `buymenu.js` | 六类轮盘、阵营标志、余额、购买时间、枪价和人物预览。背景使用当前地图的本地静态图加模糊，人物光照和材质仍有差异。 |
| `source_budget.png`、`source_details.png` | 本机武器定义、回合金额、`ItemStatsDisplay` | 余额 $800 时选择 $3300 的 AUG 显示还差 $2500，未向引擎提交购买。预览显示 30/90。武器数据包括初始弹药、击杀奖励、单发伤害、每秒射击次数和护甲穿透。未能确认后坐力控制和精准射程的换算，暂不显示这两项。 |
| `legacy_purchase.jpg`、`legacy_compact.jpg`、`source_return.png` | 客户端第一人称画面与断开后的菜单 | 按 4 打开步枪分类，按下方向键选中 AUG，回车购买。余额从 16000 降至 12700，HUD 显示 30 / 90 发。计分栏可切换到底部人数模式，HUD 比例 0.70。断开后重新显示主菜单。对局 HUD 由 RocketUI 绘制。 |

## 可复验范围

- 本机 `panorama/code.pbin` 包含 302 份 XML、213 份 CSS、207 份 JS 和 4 份 CFG。测试逐份比对前三类解码文本，并检查主要页面引用。这不代表全部脚本都已经执行。
- 人物和武器使用本机模型、骨骼与材质。52 组数据中包含两阵营的 6 组动作和 46 组持枪姿势。预览由运行时绘制，姿势数量不等于完整动画数量。
- [运行步骤](README.md#原始资源与实机测试)使用隔离游戏副本和控制台输入。菜单 PNG 由游戏内 WebKit 视图导出，JPEG 由引擎截取。两者不做图片拼接。自动流程覆盖指定路径，不验证每个物理按键、硬件鼠标操作、完整联机体验或逐像素一致性。

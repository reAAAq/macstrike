# CS:GO Legacy 界面核对

## 版本和证据

当前安装的 `csgo/steam.inf` 记录了 `PatchVersion=1.38.8.1`、`SourceRevision=8413246` 和 `VersionDate=Oct 12 2023`。资源目录名中的 1.38.7.9 已经过时。这里按这份 2023 年 10 月 Legacy 安装核对，不能用它证明停服前某一天每个账号看到的内容。

[Insights 的主菜单画面](https://insights.gg/ja/blog-ja/how-to-record-cs-go-gameplay)包含 2023 年 8 月的两条新闻、左侧竖排导航、右侧人物和好友栏。文章发布较晚，截图没有给出精确的客户端构建号。新闻日期和标题另用 [Steam 公告存档](https://store.steampowered.com/news/posts/?appids=730&feed=steam_community_announcements&enddate=1693524157) 核对。选队、购买的早期公开截图只用于比对控件位置和分组。

本机 ARM64 客户端在游戏窗口里用 WebKit 解释原布局、转换样式并运行脚本，用 WebGL 2 画人物和武器。没有加载 Valve 的闭源 Panorama 运行库。以下核对区分源文件、运行时行为和最终画面。原始文件内容相同只说明读取完整，无法保证布局、光照、字体、交互和服务全部一致。

## 画面和内容

| 实机截图 | 核对依据 | 结果与差异 |
| --- | --- | --- |
| `source_mainmenu.png` | 上述主菜单画面、`mainmenu.xml`、`mainmenu.js` | 左侧导航、新闻区、右侧账号栏和人物预览可见。参考图中的背景、武器和人物与账号及场景选择有关。当前未安装背景 WebM，显示本地 Dust II 的 1080p 静态图和持步枪的 SAS。 |
| 首页新闻和活动 | `mainmenu_news.js`、[8 月 31 日公告](https://store.steampowered.com/news/app/730/view/5141476355659151610)、[8 月 3 日公告](https://store.steampowered.com/news/app/730/view/5124585319849773926) | 读取缓存的英文标题、日期和首段。顺序为 Your Time is Now、A Level Playing Field。缩略图沿用脚本的后备图。没有还原线上巴黎赛事促销、个人库存或好友数据。离线模式触发原脚本的 Legacy 服务受限提示，部分文字为英文。 |
| `source_quit.png`、`source_settings.png` | 原确认框与 `layout/settings/settings.xml` | 确认框可取消，设置可用 Esc 退出。只接入部分本地数值和枚举。显示控件不代表其功能已全部可用。 |
| `source_play.png` | `mainmenu_play.xml`、`mainmenu_play.js`、本地 `gamemodes.txt` | 机器人练习、模式标签、可用地图卡片和开始按钮。实测选中 Mirage，实际启动了对应地图。没有联网匹配。 |
| `source_loadingscreen.png` | `loadingscreen.js`、地图概览 DDS 和坐标数据 | 地图名、模式、CT / T 出生点、A / B 点、进度条和继续操作。 |
| `source_teamselectmenu.png` | [Valve 问题跟踪页中的选队截图](https://github.com/ValveSoftware/csgo-osx-linux/issues/2643)、`teamselectmenu.js` | 左 T 右 CT，双方名单、人数、计时器和 3D 人物可见。实测双方各 5 个机器人，选择 CT 成功。人物光照与原引擎有差别。 |
| `source_buymenu.png`、`source_rifles.png` | [Steam 社区轮盘截图](https://steamcommunity.com/sharedfiles/filedetails/?id=2616953977)、`buymenu.xml` 和 `buymenu.js` | 六类轮盘、阵营标志、余额、购买时间、枪价和人物预览。背景模糊和材质仍有差异。 |
| `legacy_purchase.jpg`、`source_return.png` | 客户端第一人称画面与断开后的菜单 | 按 4 再按 1 购买 AUG，余额从 16000 降至 12700，HUD 显示 30 / 90 发。断开后重新显示主菜单。对局 HUD 仍由 RocketUI 绘制。 |

## 可复验范围

- 本机 `panorama/code.pbin` 包含 302 份 XML、213 份 CSS、207 份 JS 和 4 份 CFG。测试逐份比对前三类解码文本，并检查主要页面引用。这不代表全部脚本都已经执行。
- 人物和武器使用本机模型、骨骼与材质。52 组数据中包含两阵营的 6 组动作和 46 组持枪姿势。预览由运行时绘制，姿势数量不等于完整动画数量。
- [运行步骤](README.md#原始资源与实机测试)使用隔离游戏副本和控制台输入。菜单 PNG 由游戏内 WebKit 视图导出，JPEG 由引擎截取。两者不做图片拼接。自动流程覆盖指定路径，不验证每个物理按键、硬件鼠标操作、完整联机体验或逐像素一致性。

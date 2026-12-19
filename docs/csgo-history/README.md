# CS:GO 从 Hydra 前到 2020 年底

当前范围为[基础竞技和经典死斗](BASIC-MODES.md)，包括[两种模式的专服短测记录](basic-modes-events.csv)。下方历史索引用于查阅。

[2020 年引擎与基础对局核对](GAPS-2020.md)包含[40 个补丁](patch-index-2020.md)、[79 次修订](revisions-2020.csv)和[原生实测记录](../../src/tools/panorama/PORT-2020.md)。

[2019 年引擎与两种模式的缺口](GAPS-2019.md)包括[逐补丁索引](patch-index-2019.csv)、[101 次修订](revisions-2019.csv)、[年末配置专服实测](commands-2019.csv)和[武器数据对照](weapon-changes-2019.csv)。前一轮的模式加载、补人和护甲进度见[原生客户端回归记录](../../src/tools/panorama/PRACTICE.md)。

按时间补版本请从 [2017–2018 缺口与验收清单](GAPS-2018.md) 开始，另有[逐补丁索引](patch-index-2018.csv)与[2018 年配置命令核对](commands-2018.csv)。

移植评估见[源码复用与专服实测](REUSE.md)，其中包括[配置命令覆盖清单](server-commands.csv)、[四回合现金记录](local-economy.txt)和[死亡竞赛 Bot 节点映射](dm-bot-nodes.csv)。

以 2017 年 5 月 18 日的 **1.35.8.0** 为对照，之后至 2018 年底，GameTracking 留下 **85 个不同补丁版本、140 个客户端修订**。其中 81 个修订的引擎字符串记录有变化，21 个涉及下文选定的命令或配置名称。公开数据无法给出 Valve 内部引擎源码的准确修改次数。

对本项目最有用的三处差异是半场开局的连败奖励、霰弹枪弹丸分布和空间音频。Panorama 已另有兼容实现，详见[项目实机核对](../../src/tools/panorama/REFERENCE.md)。

## 基准与统计

[Kisak-Strike 作者](https://lwss.github.io/Kisak-Strike/)将代码年代定为 2017 年。[上游 README](../upstream/Kisak-Strike.md) 推荐的 731 资源清单为 `7043469183016184477`，[同一清单的安装记录](https://gitlab.com/blackletum/cstrike15_src-ci-fixes-from-kisak-strike)标为 Hydra 前的 5 月 18 日。因此用[当天的 steam.inf](https://raw.githubusercontent.com/SteamTracking/GameTracking-CS2/42288471be8289efd090cae322b1debd41f4a06a/csgo/steam.inf)作比较起点。它记录了 ClientVersion 500、SourceRevision 3971252。没有证据能把本地改过的所有源码精确对应到这一修订。

本机资源（`game/csgo/steam.inf`）为 2023-10-12 的 1.38.8.1。下表按历史 `steam.inf` 的 VersionDate 归年。SteamDB 用 UTC 记录上线日期，所以[年末版本](https://raw.githubusercontent.com/SteamTracking/GameTracking-CS2/8628c4fedcd48655009478deb06182331510857b/csgo/steam.inf)写的是 12 月 21 日，[SteamDB](https://steamdb.info/patchnotes/3422056/)显示 22 日。

| 范围 | 补丁版本数 | 客户端修订数 | 引擎文本有变化的修订 | 选定名称有增减的修订 | 首末补丁 |
|---|---:|---:|---:|---:|---|
| 2017 年基准之后 | 35 | 54 | 38 | 9 | 1.35.8.1 → 1.36.1.8 |
| 2018 全年 | 50 | 86 | 43 | 12 | 1.36.1.9 → 1.36.7.2 |
| **本次合计** | **85** | **140** | **81** | **21** | **1.35.8.1 → 1.36.7.2** |

## 更新对照

时间线采用引用页面的日期。表中给出与本项目关系较大的变更，包含测试里程碑。测试分支没有单独并入上面的数字。

| 时间 | 引擎、运行时和工具变化 | 对本项目的意义 |
|---|---|---|
| 2017 年 10 至 11 月 | [10 月开始测试声音遮挡](https://steamdb.info/patchnotes/2226849/)，根据传播路径上的材质处理声音。[11 月默认启用](https://steamdb.info/patchnotes/2246965/)，随后[调整耳机和遮挡选项](https://steamdb.info/patchnotes/2269084/)。 | 墙后脚步、隔门开枪和转身听声应分别测。 |
| 2017 年 11 月 | [升级 SteamNetworkingSockets](https://steamdb.info/patchnotes/2302407/)以改善中继连接。[优化玩家入服时的初始状态传输、网络字符串表和 GOTV+ 延迟](https://steamdb.info/patchnotes/2323593/)，快速转向时的 3D 声音响应也有改进。 | 本地模式优先检查入服卡顿。原公告提及的 SSE4 优化需在 ARM64 上另做性能验证。 |
| 2018 年 4 至 5 月 | [默认流式读取音频，换弹声跟随玩家](https://blog.counter-strike.net/2018/04/20400/)。[移除旧音频缓存命令，修复地图内嵌 MP3 和位移曲面碰撞问题](https://blog.counter-strike.net/2018/05/20410/)。 | 可分开验证冷启动、移动换弹、自定义地图和坡面碰撞。 |
| 2018 年 6 至 7 月 | [6 月 19 日预览 Panorama](https://blog.counter-strike.net/2018/06/20482/)，[7 月 6 日 Windows 可选](https://steamdb.info/patchnotes/2925636/)，[7 月 11 日 macOS、Linux 可选](https://steamdb.info/patchnotes/2938054/)，之后[修正加载页地图和记分板](https://steamdb.info/patchnotes/2957473/)。 | 关键在界面与引擎交换的状态、输入焦点和加载顺序。 |
| 2018 年 8 月 | [全平台默认启用 Panorama](https://steamdb.info/patchnotes/3001459/)，[修正本地化与宽高比](https://steamdb.info/patchnotes/3010936/)。[8 月 17 日仍有临时旧版入口](https://steamdb.info/patchnotes/3039481/)，[8 月 30 日取消 Scaleform 回退](https://steamdb.info/patchnotes/3076101/)。 | 现有菜单走 WebKit，部分对局 HUD 走 RocketUI。需要分别验收。 |
| 2018 年 8 至 9 月 | [GSI 增加炸弹、自由视角和回合结果](https://steamdb.info/patchnotes/3017529/)。[GOTV+ 支持单实例双路广播，记分板增加加时数据](https://steamdb.info/patchnotes/3083486/)。 | 观战和外部状态接口可以独立核对。 |
| 2018 年 10 月 | [增加按玩家位置播放的语音，修复记分板异步事件堆积导致的性能问题](https://steamdb.info/patchnotes/3197461/)。 | 检查玩家语音空间定位和长局 UI 帧时间。 |

| 时间 | 游戏逻辑、地图与服务变化 |
|---|---|
| 2017 年 5 至 11 月 | [Hydra 上线](https://blog.counter-strike.net/2017/05/18711/)，引入搭档模式等玩法。[Five-SeveN 调整移动精度](https://steamdb.info/patchnotes/2048436/)。[新版 Dust II 替换旧图](https://steamdb.info/patchnotes/2210227/)。行动结束后[搭档模式与飞人狙击常驻](https://steamdb.info/patchnotes/2281443/)，[匹配默认使用信任系数](https://blog.counter-strike.net/2017/11/19594/)。 |
| 2017 年 12 月至 2018 年 2 月 | [先开放新版霰弹枪散布测试](https://blog.counter-strike.net/2017/12/19793/)，[2 月 9 日官方匹配启用](https://steamdb.info/patchnotes/2510352/)。各型号的弹丸分布有特定图案。 |
| 2018 年 4 至 6 月 | [Dust II 回到现役图池，替换 Cobblestone](https://steamdb.info/patchnotes/2708684/)。[调整 CZ75、M4A1-S 备弹和 MP7 价格，修改 Mirage](https://steamdb.info/patchnotes/2856178/)。 |
| 2018 年 8 至 10 月 | [MP5-SD 与 MP7 共用装备槽](https://steamdb.info/patchnotes/3036133/)，[10 月进入竞技匹配并更新 FBI 模型](https://steamdb.info/patchnotes/3177267/)。[10 月 9 日调整半场经济](https://steamdb.info/patchnotes/3197461/)，开局按已有一败计算，输掉手枪局基础奖励从 1400 增至 1900，再输为 2400。此处描述的是当时规则。 |
| 2018 年 12 月 | [危险区域上线，游戏转为免费](https://steamdb.info/patchnotes/3373687/)。[年末的 1.36.7.2](https://steamdb.info/patchnotes/3422056/) 没有官方说明，自动记录中可见本地化修订。 |

## 本地代码核对

核对时 MacStrike 提交为 `a3ead5b0`。以下是源码、配置和本地二进制的静态检查结果，尚未实测对局行为。

1. **半场经济。** 竞技配置（`game/csgo/cfg/gamemode_competitive.cfg#L25`）已写入 `mp_starting_losses 1`。[规则初始化](../../src/game/shared/cstrike15/cs_gamerules.cpp#L7895)把两队连败数清零，[基础金额](../../src/game/shared/cstrike15/cs_gamerules.cpp#L14749)默认 1400。未找到该变量的注册。实测应控制击杀、下包与剩余资金，分开检查开局和换边。
2. **霰弹枪。** [共享开火逻辑](../../src/game/shared/cstrike15/fx_cs_shared.cpp#L461)按每颗弹丸随机取半径和角度，未找到 `weapon_accuracy_shotgun_spread_patterns`。建议固定武器、距离、姿态和弹序，比较多次弹着点分布。
3. **声音。** [构建条件](../../src/engine/engine_inc.cmake#L505)把 Valve HRTF 绑定到 Linux64 的可选库。当前 ARM64 构建未见这个定义。[源码](../../src/engine/audio/private/snd_wave_source.cpp#L3475)仍保留旧缓存命令，也有[异步读取逻辑](../../src/engine/audio/private/snd_wave_data.cpp#L94)。不能仅凭已有音频输出推断空间音频、缓存策略和遮挡行为一致。
4. **MP5-SD。** [名称映射](../../src/game/shared/cstrike15/cs_weapon_parse.cpp#L83)指向 MP5NAVY，底层仍注册[旧实体名](../../src/game/shared/cstrike15/weapon_csbasegun.cpp#L63)。完整性需要通过装备槽互换、购买、掉落和拾取来确认。
5. **联网。** [排队发包线程](../../src/engine/net_ws_queued_packet_sender.cpp#L17)和[并行快照路径](../../src/engine/sv_main.cpp#L2125)已存在。配置名称变化只能用来找检查入口，不能据此判定具体算法是否缺失。

## 一键统计与数据范围

双击 [csgo_update_history.command](../../scripts/csgo_update_history.command) 可联网重建 [versions.csv](versions.csv)，再输出本次范围和年度全表。需要 Python 3、Git 及 GitHub 访问权限。已有 CSV 时，下列命令可从工作区根目录离线运行。

```bash
./scripts/csgo_update_history.py
./scripts/csgo_update_history.py --after 0 --through 2023
./scripts/csgo_update_history.py --after 633 --through 2018
```

| 年份 | 补丁版本数 | 客户端修订数 | 引擎文本变化 | 选定名称增减 |
|---|---:|---:|---:|---:|
| 2017 全年 | 52 | 82 | 54 | 17 |
| 2018 | 50 | 86 | 43 | 12 |
| 2019 | 61 | 101 | 52 | 6 |
| 2020 | 40 | 79 | 39 | 6 |
| 2021 | 38 | 75 | 35 | 2 |
| 2022 | 35 | 56 | 25 | 2 |
| 2023 截至 6 月 5 日 | 12 | 15 | 2 | 0 |

- [SteamDB 说明](https://steamdb.info/faq/#does-steamdb-have-an-api)不允许自动抓站。脚本使用其[补丁页](https://steamdb.info/patchnotes/3422056/)引用的 [GameTracking](https://github.com/SteamTracking/GameTracking-CS2) 公开 Git 历史。结束点固定为[最后一份跟踪到的 Source 1 版本文件](https://github.com/SteamTracking/GameTracking-CS2/blob/d80b24ab88ef01717b28d93a0a5b2f03c6a98a62/csgo/steam.inf)，没有拼入 CS2 或本机较晚的孤立版本。
- 每行代表一次归档的 ClientVersion。按 VersionDate 分组，PatchVersion 在所选范围内去重。同一版本可能跨年，如 1.36.7.2。VersionDate、追踪时间 TrackedUTC、Steam BuildID、SourceRevision 含义各异。不能把相邻编号相减当作发布次数。
- PatchExample 为 25 个重点补丁版本人工核对的 SteamDB 示例。同一补丁的多个修订共用参考链接，并未逐一匹配 BuildID。每行的 Commit 可查当时的版本文件。测试分支、未归档的发布及未改版本文件的内容更新可能不在表内，例如 [Panorama 预览期的独立更新](https://steamdb.info/patchnotes/2893851/)。
- EngineTextChanged 检查同一客户端修订中引擎字符串清单是否修改，排除文件创建、删除及独立维护提交。记录来自多个平台，包含工具和构建噪声，不能代表 macOS 动态库的改动次数。EngineCommits 给出对应记录。
- AddedNames、RemovedNames 仅筛选独占一行、带 cl、sv、net、r、mat、snd、voice、tv、demo、host、vprof、fps 下划线前缀的小写名称。[脚本](../../scripts/csgo_update_history.py)按文件比对并在同一修订内合并。名称可能只是被引用，也可能受追踪器提取方式影响。未变更字符串的代码修改无法被这种方法发现。

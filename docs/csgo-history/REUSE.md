# CS:GO Legacy 哪些代码可以沿用，哪些需要自己写

**保留当前 ARM64 主干，第一步补半场经济。** 已用本机专服录制四回合，并用公开解析器读出了现金差异。第二步把武器身份和属性类型补齐。对散布、双耳音频和 Bot 决策各建一项独立测试，再动共享代码。纯离线竞技暂时可以沿用 Bullet、NetChannel 和现有 Bot 状态机。

这里按两个目标拆开估算。第一阶段按 [2018 年底数据](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/scripts/items/items_game.txt) 验收，第二阶段追到本机 1.38.8.1 的 2023 年资源（`game/csgo/steam.inf`）。引擎各模块年代不同，例如[本机用户消息表](../../Kisak-Strike/game/shared/cstrike15/cstrike15_usermessages.proto#L1)标注取自 2020 年。资源版本号无法代表 C++ 规则版本。

## 先看专服实际缺口

用本机已有的 `srcds_osx` 在独立副本运行，回环地址、LAN、`game_type 0`、`game_mode 1`、`de_dust2`。从 19 个 `gamemode_*.cfg` 文件按行取首个命令名，忽略注释、转小写、去重。逐个查询 [help](../../Kisak-Strike/engine/cvar.cpp#L1109) 的 `FindCommandBase` 结果。214 个唯一配置名中 163 个已注册、51 个未注册，另有 5 个额外探针。全部 219 项都有明确答复，见[逐项结果及配置行号](server-commands.csv)。

| 单份配置 | 已注册 / 总数 | 未注册的主要内容 |
|---|---:|---|
| 常规竞技（`game/csgo/cfg/gamemode_competitive.cfg#L24`） | 109 / 113 | `mp_starting_losses`、`cash_team_bonus_shorthanded`、`mp_technical_timeout_per_team`、`mp_technical_timeout_duration_s` |
| 休闲 | 110 / 111 | 少人补偿 |
| 双人竞技 | 109 / 112 | 少人补偿和两个技术暂停变量 |
| 死亡竞赛 | 109 / 113 | `mp_bot_ai_bt`、`healthshot_healthboost_time`、`sv_health_approach_enabled`、`sv_health_approach_speed` |
| 危险区域 | 98 / 130 | 缺 32 项，建议单列模式评估 |

以上只衡量**同一个专服进程中的名称注册**。其他模式没有逐个启动，短局等覆盖文件未合并。客户端专用、按需注册的变量可能无法查到。即使全部注册，仍需单独测行为。关闭专服时有若干 VPK 文件未关闭的警告，进程退出码为 0。

## 经济和暂停

用 [demoinfocs v3.3.0](https://github.com/markus-wa/demoinfocs-golang/tree/v3.3.0) 直接读取本机 GOTV 录像。记录回合事件，在每帧完成后再读取 [Money()](https://github.com/markus-wa/demoinfocs-golang/blob/v3.3.0/pkg/demoinfocs/common/player.go#L257)。四名静止 Bot，每边两人，关闭购买和个人现金奖励，按 T、T、CT、T 顺序清空相应队伍，排除热身和重开事件。下表为每位队员的余额，两位队友在每次结算时余额相同。

| 正式局 | T 结果 | T 余额 | CT 余额 | T 本局变化 |
|---|---|---:|---:|---:|
| 开局 | — | 800 | 800 | — |
| 1 | 输 | 2200 | 4050 | +1400 |
| 2 | 输 | 4100 | 7300 | +1900 |
| 3 | 赢 | 7350 | 8700 | +3250 |
| 4 | 输 | 8750 | 11950 | +1400 |

**同一队三次败局的基础收入**，本机实测为 **1400、1900、1400**。按[2018 年 10 月规则](https://steamdb.info/patchnotes/3197461/)应为 **1900、2400、1400**，前两局累计少 1000。按[2019 年 3 月规则](https://steamdb.info/patchnotes/3643227/)推算为 **1900、2400、2400**。另测[满档胜一局再输应得 2900](https://blog.counter-strike.net/2019/05/24172/)。历史列按规则推算，尚未取得原版相同条件录像。

| 环节 | 可直接沿用 | 要自行完成 |
|---|---|---|
| 结算 | [RoundWin 的调用点](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L13675)、[奖励表](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L14847)、[AddTeamAccount](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L16625)、[AddAccount](../../Kisak-Strike/game/server/cstrike15/cs_player.cpp#L5991)、[余额同步](../../Kisak-Strike/game/server/cstrike15/cs_player.cpp#L479) | 替换 [RoundWin 内共享 m_iLoserBonus 的计算](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L7507)。分别保存两队档位，按本局开始时的档位发钱，再推进下一局。2018 胜局清零，2019 胜局降一档。8058 附近另有一段已注释的旧逻辑 |
| 初始化和恢复 | [重开](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L7895)、[换边](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L8796)、[读档](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L12948) | 新增起始档和双方独立的存档字段，读旧档时兼容。常规竞技起始为 1，短局覆盖（`game/csgo/cfg/gamemode_competitive_short.cfg#L3`）为 2。不要全局提高基础败局奖金，否则胜后首败也会错 |
| 少人和暂停 | [现有战术暂停](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L15288)的冻结、提示和倒计时机制 | 独立记录技术暂停原因、各队次数和重连恢复。直接调用原函数会扣战术次数。少人奖励要另验离线、人机替补、断线、被踢等资格条件。配置里的 1000、120 秒和 1 次只给出参数 |

[Get5 的自动技术暂停](https://github.com/splewis/get5/blob/64456fccd1010a67969879b871ec1e982aa684a3/scripting/get5/pausing.sp#L71)和[备份](https://github.com/splewis/get5/blob/64456fccd1010a67969879b871ec1e982aa684a3/scripting/get5/backups.sp#L231)有实际可读的状态处理。它依赖 SourceMod，规则可配置，适合提取边界测试。纯离线 Bot 阶段可推迟断线和技术暂停。

## 武器细到属性和调用点

沿用 [BuildEconWeaponKV](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L162)、[装备加载和别名](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L269)、[静态属性回填](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L1082)及[运行时属性访问器](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L1365)。静态检查取各 prefab 的直接 `attributes` 数值键，分别和 `ms_vecWeaponInfoLookup.Insert`、`GET_WEAPON_ATTR_FUNC` 的显式字符串对照。未展开继承、动态拼接和其他手写分支。

| 物品 | 直接数值键 | 两条路径至少一条同名 | 两条路径均未找到 |
|---|---:|---:|---|
| MP5-SD（`game/csgo/scripts/items/items_game.txt#L24329`） | 53 | 52 | rumble effect |
| MAG-7（`game/csgo/scripts/items/items_game.txt#L26340`） | 52 | 50 | rumble effect、spread seed |
| Nova（`game/csgo/scripts/items/items_game.txt#L26488`） | 54 | 52 | 同上 |
| Sawed-Off（`game/csgo/scripts/items/items_game.txt#L26643`） | 52 | 50 | 同上 |
| XM1014（`game/csgo/scripts/items/items_game.txt#L26786`） | 54 | 52 | 同上 |

**MP5-SD 有一个同名却丢信息的例子。** 物品 23（`game/csgo/scripts/items/items_game.txt#L28872`）复用 MP7 实体，独立动画，has silencer 为 2（`game/csgo/scripts/items/items_game.txt#L24373`）。另两把消音枪的值为 1。[HasSilencer](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L1388)通过 [GetAttribute_bool](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L1225) 把两个值都变成真。[右键处理](../../Kisak-Strike/game/shared/cstrike15/weapon_csbasegun.cpp#L553)用这个布尔值决定是否尝试拆装。建议保留原始整数，拆开“带消音器”和“允许切换”两个判断。用 MP5-SD、MP7、USP-S、M4A1-S 对测右键、丢捡、音效和观战。当前证据只证明该路径丢失区分，未实机复现错误拆卸。

**霰弹枪缺的是每颗弹丸的偏移生成。** 保留 [FX_FireBullets 的整枪误差](../../Kisak-Strike/game/shared/cstrike15/fx_cs_shared.cpp#L430)、[命中判定入口](../../Kisak-Strike/game/shared/cstrike15/fx_cs_shared.cpp#L564)和现有[发送](../../Kisak-Strike/game/server/cstrike15/te_shotgun_shot.cpp#L72)与[接收](../../Kisak-Strike/game/client/cstrike15/c_te_shotgun_shot.cpp#L112)。每发事件已有随机种子与后坐力序号。物品表 266 号属性（`game/csgo/scripts/items/items_game.txt#L44673`）是另一份按武器定义的整数种子。给它单独的读取路径，在[预生成弹丸偏移处](../../Kisak-Strike/game/shared/cstrike15/fx_cs_shared.cpp#L461)增加共享策略。已有[后坐力表](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L1480)处理的是另一个量。

Valve [TF2 的固定弹丸表](https://github.com/ValveSoftware/source-sdk-2013/blob/20709ee115380dea9bdab5da70243262d25ae1dd/src/game/shared/tf/tf_fx_shared.cpp#L112)能说明分支怎么组织。具体图案、数值和随机顺序不能当作 CS:GO 实现。按[原版说明](https://blog.counter-strike.net/holiday-spread/)固定武器、距离、姿态、开火序号，对照同版本受控弹着点，分别检查图案与整体漂移。缺样本时保留原分支，标注实验结果。

## Bot 决策有现成脚本，也有可编译的执行库

死亡竞赛配置（`game/csgo/cfg/gamemode_deathmatch.cfg#L113`）指定了 bt_default.kv3（`game/csgo/scripts/ai/deathmatch/bt_default.kv3`）。递归跟随 `file` 和 `config`，按文件去重，得到主树、1 份参数和 7 个模块。按显式 `type` 字段统计，90 处、42 种，含传感器形状。以下是工程拆分建议，见[每种类型、引用行和候选函数](dm-bot-nodes.csv)。这组数据只针对本机死亡竞赛，不外推到 2018 竞技。

| 类别 | 类型 / 出现次数 | 复用和验证方式 |
|---|---:|---|
| 通用控制流 | 6 / 29 | [BehaviorTree.CPP 4.9.1](https://github.com/BehaviorTree/BehaviorTree.CPP/blob/4.9.1/src/bt_factory.cpp#L118) 有 Fallback、Sequence、Parallel、SubTree、Repeat、ForceSuccess。核对抢占、循环、子树作用域和同时成功条件 |
| 已有动作或感知候选 | 12 / 23 | 复用 [ComputePath](../../Kisak-Strike/game/server/cstrike15/bot/cs_bot_pathfind.cpp#L1896)、[可见性](../../Kisak-Strike/game/server/cstrike15/bot/cs_bot_vision.cpp#L417)、[攻击](../../Kisak-Strike/game/server/cstrike15/bot/cs_bot_statemachine.cpp#L368)、[装备选择](../../Kisak-Strike/game/server/cstrike15/bot/cs_bot_weapon.cpp#L551)。适配动作开始、执行中、失败、取消 |
| 首轮按自定义处理 | 24 / 38 | 黑板中实体记忆和过期、评分与去重、距离权重、反应时间、选点、战斗走位等。底层仍可调用现有导航、装备和时钟。比如治疗树（`game/csgo/scripts/ai/modules/bt_heal_if_needed.kv3`）已有阈值和等待时间，[医疗针](../../Kisak-Strike/game/shared/cstrike15/item_healthshot.cpp#L141)已有加血，需接通决策和装备使用 |

推荐先在工具侧用 [ValveKeyValue 的 C# KV3 读取器](https://github.com/ValveResourceFormat/ValveKeyValue/blob/cbabd339389c7200dcf9be56cce0695960f843d4/ValveKeyValue/ValveKeyValue/Deserialization/KeyValues3/KV3TextReader.cs)校验和转换文本。此项只查过源码。运行侧可用独立 C++17 目标封装行为树，本机[游戏编译默认是 GNU++14](../../Kisak-Strike/cmake/source_posix_base.cmake#L26)。通过窄接口传递实体句柄、游戏时间和动作结果。先只记录树的决策，与[当前状态机](../../Kisak-Strike/game/server/cstrike15/bot/cs_bot_update.cpp#L880)对比，随后逐项交接控制权。两者同时驱动移动或开火会冲突。只追 2018 竞技可跳过这一步。

本机 Apple Clang 21、arm64 上，4.6.2 随附的 lexy 有[成员拼写错误](https://github.com/BehaviorTree/BehaviorTree.CPP/blob/4.6.2/3rdparty/lexy/include/lexy/input_location.hpp#L165)，改测未修改的 4.9.1，构建通过。[独立探针](bt-probe.cpp)组合 6 种控制节点和自定义动作，实际输出 `status=PASS count=2`。测试使用合成 XML，未加载游戏 KV3，也未链接进专服。

## 引擎底层取舍

**物理先保留现有实现。** 三套头文件都标注 `VPhysics031`。去掉注释、按声明顺序比较 `virtual` 函数名，保留条件编译段。仅用于发现接口差异，未生成或比较二进制虚表。

| 头文件 | IPhysicsEnvironment | IPhysicsObject | 直接证据 |
|---|---:|---:|---|
| [本机](../../Kisak-Strike/public/vphysics_interface.h#L671) | 78 | 91 | 有预测命令、恢复和 [SetSphereRadius](../../Kisak-Strike/public/vphysics_interface.h#L800) |
| [Valve SDK 2013](https://github.com/ValveSoftware/source-sdk-2013/blob/20709ee115380dea9bdab5da70243262d25ae1dd/src/public/vphysics_interface.h#L770) | 69 | 83 | GetSphereRadius 后直接是 GetEnergy。本机中间多一个 SetSphereRadius |
| [AlliedModders csgo](https://github.com/alliedmodders/hl2sdk/blob/9cf2f325ea273559c7cae27b4f98518c18b8e322/public/vphysics_interface.h#L669) | 71 | 89 | 缺本机环境末尾 7 个方法和对象末尾 2 个方法 |

[VPhysics-Jolt 自述](https://github.com/misyltoad/VPhysics-Jolt/blob/4c9016b0426ec5272e7b7b5e16ec7977bae22a9d/README.md#L56)也提到 CS:GO 接口的额外依赖。不要按版本字符串直接换动态库。本项目 [Bullet 的 IsPredicted 返回 false，恢复函数只报警](../../Kisak-Strike/vphysics_bullet/Physics_Environment.cpp#L1351)，[客户端](../../Kisak-Strike/game/client/physics.cpp#L626)据此跳过物理恢复分支。这里特指 VPhysics 物体，不能推断所有玩家移动预测都缺失。若确需物体回滚，要补对象状态保存、恢复、销毁和命令生命周期。

投掷物偏差先测游戏层的 [ResolveFlyCollisionCustom](../../Kisak-Strike/game/shared/cstrike15/basecsgrenade_projectile.cpp#L347) 和 [PhysicsClipVelocity 调用](../../Kisak-Strike/game/shared/cstrike15/basecsgrenade_projectile.cpp#L461)。可参考 [practice-mode 记录与重投](https://github.com/splewis/csgo-practice-mode/blob/e77a7c7140f0b16dd00c6d345395ed9a90b02bb0/scripting/practicemode/grenade_utils.sp#L154)，固定初始位置、速度、地图和 tickrate，比对首碰点、法线、反弹速度、停止点。先定位首个差异再决定要动哪层。

**协议按具体消息核对。** 比较 `CS_UM_*` 名称和数字，本机 71 对在 [AlliedModders](https://github.com/alliedmodders/hl2sdk/blob/9cf2f325ea273559c7cae27b4f98518c18b8e322/public/game/shared/csgo/protobuf/cstrike15_usermessages.proto#L141) 和 [demoinfocs](https://github.com/markus-wa/demoinfocs-golang/blob/v3.3.0/pkg/demoinfocs/msg/proto/cstrike15_usermessages.proto#L80) 中全部同名同号。前者多 79–81，后者多 79–83。两者均可作对照表，枚举相同仍需核对字段、收发和 UI。即使本机表里有 SurvivalStats，也不能据此认定危险区域能玩。若需要 C++ 对照解析，可读 Valve [ParseGameEvent 和 ParseStringTableUpdate](https://github.com/ValveSoftware/csgo-demoinfo/blob/049f8dbf49099d3cc544ec5061a7f7252cce7b82/demoinfogo/demofiledump.cpp#L465)。离线场景保留 [NET_SendPacket](../../Kisak-Strike/engine/net_ws.cpp#L2554)、快照、预测和 Demo。[GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets/blob/27706bd740db333167f4c6b7f7bf7723479f8aaa/include/steam/isteamnetworkingsockets.h) 只在需要新传输层时再评估。

**音频复用算法，自己接混音器。** [Steam Audio 的双耳效果](https://github.com/ValveSoftware/steam-audio/blob/v4.8.1/core/src/core/binaural_effect.cpp)和[直达声效果](https://github.com/ValveSoftware/steam-audio/blob/v4.8.1/core/src/core/direct_effect.cpp)已有实现。需自行适配[旧 Phonon 接入](../../Kisak-Strike/engine/audio/private/snd_wave_data.cpp#L3652)、声源生命周期、坐标、采样块和[遮挡增益](../../Kisak-Strike/engine/audio/private/snd_dma.cpp#L2899)，防止同一遮挡衰减两遍。按[独立脉冲测试](PORTING.md#在本机验证-steam-audio)，先以最近邻模式建立基准，双线性插值需要再验。

## 许可和源码边界

下列按所查版本的主许可证分类。技术上能调用和可随项目发布需要分开核实，尤其是附带的第三方库、二进制 SDK 和游戏资源。

- [demoinfocs](https://github.com/markus-wa/demoinfocs-golang/blob/v3.3.0/LICENSE.md)、[BehaviorTree.CPP](https://github.com/BehaviorTree/BehaviorTree.CPP/blob/4.9.1/LICENSE)、[ValveKeyValue](https://github.com/ValveResourceFormat/ValveKeyValue/blob/cbabd339389c7200dcf9be56cce0695960f843d4/LICENSE)、[VPhysics-Jolt](https://github.com/misyltoad/VPhysics-Jolt/blob/4c9016b0426ec5272e7b7b5e16ec7977bae22a9d/LICENSE)采用 MIT 类条款。[csgo-demoinfo](https://github.com/ValveSoftware/csgo-demoinfo/blob/master/LICENSE) 和 [GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets/blob/master/LICENSE) 为 BSD 类。[Steam Audio 源码](https://github.com/ValveSoftware/steam-audio/blob/v4.8.1/LICENSE.md)为 Apache 2.0。集成时逐项保留所需声明。
- [Get5](https://github.com/splewis/get5/blob/64456fccd1010a67969879b871ec1e982aa684a3/LICENSE) 与 [practice-mode](https://github.com/splewis/csgo-practice-mode/blob/master/LICENSE) 为 GPLv3 项目。建议保留在原插件环境用于对照，避免未经许可兼容性核对就把实现混入游戏 DLL。
- [Valve Source 1 SDK](https://github.com/ValveSoftware/source-sdk-2013/blob/master/LICENSE)有免费分发、用途和声明等条件。AlliedModders 分支需逐文件核实。[本机主干的说明](../../Kisak-Strike/README.md#L81)和[参考仓库的来源声明](https://github.com/nillerusr/source-engine/blob/9f9a2053b7a449ec8389c3eeaad693aa113396ec/README.md#L13)都应单独审查。后者自述源于 2018 TF2 泄露，不能据公开可读就推定可自由移植。商业发布或再分发前另核实基础代码和素材授权。

## 复测入口

本次只新增外部测试和分析。源码对照起点 `a3ead5b0`，复查到 `b5d8c482` 时变更限于图形侧。运行使用现有二进制，未从该提交重编。专服和服务端库 SHA-256 前 16 位分别是 `ddf871a952d67fc1`、`e35531d1163db4b2`。

从工作区根目录运行[回放读取器](../../scripts/csgo-demo-audit/main.go)，传入自己的 CS:GO GOTV 文件绝对路径。首次需下载锁定的 Go 依赖。

```sh
cd scripts/csgo-demo-audit
go run . /absolute/path/match.dem
```

[本次输出](local-economy.txt)中 `money` 后是游戏 tick，方括号内为队伍编号、局内用户号和余额。2 为 T，3 为 CT。`end` 记录 tick、获胜方、原因。分析从 tick 484 正式开局算起。头部帧数和解析器帧索引分别保留，不用它们计算收入。未附带原始录像或游戏文件。

复现本次局面时，在隔离的本地测试服开 GOTV，设定 4 个 Bot、禁自动平衡、停止 Bot、起始资金 800、购买时间 0、个人奖励关闭、冻结和回合重启各 1 秒。结束热身，开始录像并重开比赛。首局开始后分别执行 `bot_kill all t` 两次、`bot_kill all ct` 一次、`bot_kill all t` 一次，每次间隔约 6.75 秒并检查已进入新回合。仅本地测试服开 `sv_cheats 1`，原项目配置保持不变。

独立行为树测试在已检出上游 4.9.1 的源码目录执行，关闭可选工具、日志后端和上游测试。

先在 MacStrike 根目录执行 `export MACSTRIKE_ROOT="$PWD"`，再进入依赖目录。

```sh
cmake -S . -B build -G Ninja -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF -DBTCPP_BUILD_TOOLS=OFF -DBTCPP_EXAMPLES=OFF \
  -DBTCPP_GROOT_INTERFACE=OFF -DBTCPP_SQLITE_LOGGING=OFF
cmake --build build --parallel 5
clang++ -arch arm64 -std=c++17 -Iinclude "$MACSTRIKE_ROOT"/docs/csgo-history/bt-probe.cpp \
  -Lbuild -lbehaviortree_cpp -Wl,-rpath,"$PWD/build" -o build/bt-check
./build/bt-check
```

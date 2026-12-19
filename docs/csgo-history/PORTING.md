# CS:GO Legacy 移植的源码选择和验证方案

后续的[函数对照、专服实测和复测入口](REUSE.md)记录了 19 份配置的命令查询、四回合 GOTV 现金变化、Bot 行为树和物理接口对比。

**建议保留 Kisak-Strike 的 ARM64 主干，按功能验证。** 本文假定最终目标为本机 1.38.8.1（`game/csgo/steam.inf`） 的离线对局体验。2018 年底的 1.36.7.2 可作为第一个验收版本。若只需要 2018 年规则，经济系统应在 2018 年逻辑停止，并单独固定当年的武器参数。

在核对过的公开项目中，未找到能直接合入的完整 2018 或 2023 版 CS:GO 客户端和服务端源码。以下判断依据本地 `Kisak-Strike@a3ead5b0`、历史数据和独立音频实验。没有对游戏进行修改或启动原版对局。

## 可复用的源码

| 项目 | 可以解决的问题 | 边界 |
|---|---|---|
| [Valve Source SDK 2013](https://github.com/ValveSoftware/source-sdk-2013) | [TF2 共享开火代码](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/tf/tf_fx_shared.cpp)展示了如何让两端共用固定散布逻辑 | 游戏代码覆盖 HL2、HL2DM、TF2。TF2 的弹丸图案无法证明 CS:GO 的图案 |
| [本地 nillerusr](https://github.com/nillerusr/source-engine/blob/9f9a2053b7a449ec8389c3eeaad693aa113396ec/README.md) | ARM、64 位、平台适配可逐项比对 | 本地版本自述源自 TF2 分支。[CS:S 的经济代码](https://github.com/nillerusr/source-engine/blob/9f9a2053b7a449ec8389c3eeaad693aa113396ec/game/shared/cstrike/cs_gamerules.cpp#L2509)仍沿用老规则 |
| [AlliedModders hl2sdk 的 csgo 分支](https://github.com/alliedmodders/hl2sdk/tree/9cf2f325ea273559c7cae27b4f98518c18b8e322) | 插件接口和[用户消息定义](https://github.com/alliedmodders/hl2sdk/blob/csgo/public/game/shared/csgo/protobuf/cstrike15_usermessages.proto) | 检查了该提交的文件树，没有找到 `cs_gamerules.cpp` 或 `fx_cs_shared.cpp`。协议要按目标版本确认 |
| [Get5](https://github.com/splewis/get5) 和 [demoinfocs v3](https://pkg.go.dev/github.com/markus-wa/demoinfocs-golang/v3/pkg/demoinfocs/common) | 借鉴[比赛备份与恢复](https://splewis.github.io/get5/latest/backup/)，离线读取 CS:GO Demo 里的状态和事件 | 适合建立对照测试。Demo 不会提供每项内部计算或完整双耳音频 |
| [Steam Audio](https://github.com/ValveSoftware/steam-audio) | 双耳空间化、遮挡和分频传输 | 需适配旧 Phonon 接口。当前 ARM64 版本的插值有风险，见下文 |
| [GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets) | 在需要跨互联网对战时评估传输层 | 原有 [NetChannel](../../Kisak-Strike/engine/net_ws.cpp#L2554)、快照、预测和 Demo 仍要保留。开源库本身不提供官方匹配和 Valve 中继服务授权 |
| [VPhysics-Jolt](https://github.com/misyltoad/VPhysics-Jolt) | 比较碰撞回调和物理接口设计 | [头文件对比](REUSE.md#引擎底层取舍)发现同名接口的虚函数声明存在差异，尚未验证二进制兼容性或在 macOS 构建该项目。先用现有 Bullet 复现坡面或投掷物偏差 |

## 先把不同年份分清

| 测试 | 2018 年 10 月规则 | 2019 年起需要另验的行为 |
|---|---|---|
| 同一队连续输、输、赢、输 | 三个败局的基础奖励为 1900、2400、1400 | 按 2019 年 3 月规则，胜利只减一档，三笔为 1900、2400、2400 |
| 已经达到 3400 的最高档，赢一局再输 | 先清空连败，下一次为 1400 | 2019 年 5 月的修正要求回落到 2900 |

上表依照[2018 年 10 月](https://steamdb.info/patchnotes/3197461/)、[2019 年 3 月](https://steamdb.info/patchnotes/3643227/)和[2019 年 5 月](https://blog.counter-strike.net/2019/05/24172/)的公开规则推导，限常规竞技，忽略个人奖惩、下包、超时存活和现金上限。需用目标版本样本确认最终结果。

- **首个改动建议放在服务端。** [RoundWin](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L7507)目前使用一个共享奖励金额和两队的连败数。改为双方分别记录奖励档位，独立计算本局发放金额与下一局档位。另一个相似段落在 8058–8122 行的注释里。还要核对[开局](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L7895)、[换边](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L8792)、[读档](../../Kisak-Strike/game/shared/cstrike15/cs_gamerules.cpp#L12948)。本机常规竞技（`game/csgo/cfg/gamemode_competitive.cfg#L25`）起始一败，短局（`game/csgo/cfg/gamemode_competitive_short.cfg#L3`）两败。
- **验证方式。** 用独立测试样例描述回合胜负、双方经济档位和基础奖励。再用原版离线对局记录或同版本 Demo 核对双方现金，记录购买、击杀、下包和超时等干扰因素。用[现有隔离客户端测试](../../Kisak-Strike/tools/panorama/test_client.py#L227)验证移植版。原版回放可作观测依据，回放本身不会替新服务端执行结算。

## 武器表能解决多少问题

对比 [2017 年 5 月](https://github.com/SteamTracking/GameTracking-CS2/blob/42288471be8289efd090cae322b1debd41f4a06a/csgo/scripts/items/items_game.txt)、[2018 年底](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/scripts/items/items_game.txt)与本机 2023 年（`game/csgo/scripts/items/items_game.txt#L26340`）的物品表。2017 年表未查到 `spread seed`。2018 与 2023 两份表中，MAG-7、Nova、Sawed-Off 和 XM1014 的弹丸数、散布值、散布种子和后坐力种子逐枪相同。其他参数会变，例如 AUG 的价格从 3150 变为 3300，开火周期从 0.09 秒变为 0.10 秒。

- 沿用目标版本的物品表。对[武器属性解析](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L628)加覆盖检查，区分已读取的属性、只存在于配置里的属性和由代码决定的行为。切换历史规则时也要标明参数对应的版本。
- [共享开火代码](../../Kisak-Strike/game/shared/cstrike15/fx_cs_shared.cpp#L461)仍逐颗随机取样。[服务端开火事件](../../Kisak-Strike/game/server/cstrike15/te_shotgun_shot.cpp#L72)和[客户端接收](../../Kisak-Strike/game/client/cstrike15/c_te_shotgun_shot.cpp#L112)已有随机种子、散布量和后坐力序号等字段。先验证已有消息的量化精度，避免提前改变网络协议。种子不是算法，还需要对照[原版规则](https://blog.counter-strike.net/holiday-spread/)和受控条件下的首发、连发弹着点。
- MP5-SD 定义（`game/csgo/scripts/items/items_game.txt#L24329`）使用 MP7 的实体类，动画使用 MP5-SD。装备定义 23（`game/csgo/scripts/items/items_game.txt#L28872`）标记共享槽。项目已有[旧名称映射](../../Kisak-Strike/game/shared/cstrike15/cs_weapon_parse.cpp#L296)。应核对购买、拾取、丢弃、换枪及观战时的物品编号和消音状态，避免只用实体名识别武器。

## 在本机验证 Steam Audio

使用 [Valve 官方 4.8.1 C SDK](https://valvesoftware.github.io/steam-audio/downloads.html) 的 macOS 动态库，在 M3 Pro、macOS 26.7.3 上以原生 arm64 编译[独立测试](steam-audio-probe.cpp)。动态库同时含 x86_64 和 arm64。每个方向使用新的双耳效果实例，将单声道脉冲输入默认 HRTF，取左右声道绝对峰值位置之差。没有打开音频设备。

| 44.1 kHz，每块 2048 个样本 | 左 90° | 左 45° | 正前 | 右 45° | 右 90° |
|---|---:|---:|---:|---:|---:|
| 最近邻，左减右，单位为样本 | -29 | -19 | 1 | 17 | 27 |
| 双线性，左减右，单位为样本 | 0 | 0 | 0 | 0 | 0 |

[三组参数共 30 行数据](steam-audio-arm64.txt)均显示双线性模式下两个峰值同时出现，振幅仍有差别。现象与[上游问题 581](https://github.com/ValveSoftware/steam-audio/issues/581)相符。这个检查只测到峰值位置，不能证明实机听感或所有频率的相位表现。

现有 [Phonon 路径](../../Kisak-Strike/engine/audio/private/snd_wave_data.cpp#L3652)用旧的上下文和交错缓冲区，且[构建选项](../../Kisak-Strike/engine/engine_inc.cmake#L505)限 Linux64。建议用小型适配层接入新 C API，先用最近邻处理脚步和枪声。现有[遮挡射线](../../Kisak-Strike/engine/audio/private/snd_dma.cpp#L2899)已做音量衰减，可逐步加入[材质分频处理](https://valvesoftware.github.io/steam-audio/doc/capi/guide.html)，注意避免重复衰减。用墙前后、木门、上下楼和快速转向测试，另测混音耗时和音频掉帧。

### 复验

先在 MacStrike 根目录执行 `export MACSTRIKE_ROOT="$PWD"`，再进入依赖目录。

把 C SDK 解压在临时目录下，令当前目录包含 `steamaudio/include` 和 `steamaudio/lib/osx`。本次 ZIP 的 SHA-256 为 `4a0aa5ec1176f38f0b0993a37c2259d9e86f27e22d5e24f83ec4c3cb9a1d5449`。

```bash
clang++ -std=c++17 -O2 -Wall -Wextra -arch arm64 -Isteamaudio/include \
  "$MACSTRIKE_ROOT"/docs/csgo-history/steam-audio-probe.cpp \
  -Lsteamaudio/lib/osx -lphonon -Wl,-rpath,@executable_path/steamaudio/lib/osx -o audio-probe
./audio-probe
```

目前没有原版对局现金轨迹和受控散布样本。建议先验经济与物品身份，再验射击、空间音频，最后根据实测决定网络与物理改动。危险区域牵涉独立模式、实体、地图和界面，可另行排期。

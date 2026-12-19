# 2019 年竞技和经典死斗补充实测

对应[逐版核对表](releases-2019.md)和[首批移植记录](../PORT-2019.md)。本轮基线为 `44294d48`。以下结果来自 macOS ARM64 原生客户端、本地服务器及现有 Legacy 资源。公告用于选择行为目标，发行文件和社区样例用于核对接口，测试只验证这里列出的场景。没有 Valve 内部源码提交可供逐行比对。

## 1 月的碰撞和播报

- [1 月 14 日公告](https://blog.counter-strike.net/2019/01/22628/)涉及跳蹲卡位。`hull` 用现有移动代码，在 Dust II 临时副本中复用编号 22 的薄板模型。64 和 128 tick 都能从 Bot 头顶跳蹲并落回同一实体，录像中的地面实体编号为 2。低顶下松开蹲键后仍保持蹲姿，短跳后能移动超过 35 单位，移除顶板后能站直。未覆盖所有斜坡、边缘和连续叠人。测试限定 BSP v21、修订 10535，仓库不存地图。
- [1 月 24 日公告](https://blog.counter-strike.net/2019/01/22737/)涉及落地和拆包语音。冷缓存下原来只隔 0.302 秒就触发胜利播报。复用引擎的 RIFF 解析、PCM 和 ADPCM 样本计数，以及 [IEngineSound](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/engine/IEngineSound.h) 的播放状态。以实际选中音频的时长及 GUID 控制后续播报，换轮和退出地图时清除等待状态。
- `defuse` 在 B 点安包后换边持钳拆包。两档各有一次摔伤音效，在 64 和 128 tick 下拆包分别用时 5.047 和 5.055 秒。挂载包内 `radio/bombdef.wav` 长 1.776 秒，结束后分别留出 0.301 和 0.302 秒。客户端使用 `-nosound`，验证依据是声音事件时间戳和 WAV 数据。声卡混音、旧版随机语音和脚步速度阈值仍需核对。

## 2 月的死斗观战

依据 [2 月 25 日发行记录](https://steamdb.info/patchnotes/3593817/)和[社区按键示例](https://www.reddit.com/r/CounterStrikeBinds/comments/kdm4hz/)。本地观战沿用现有有效目标检查和相机锁，编号跟随 RocketUI 队伍顺序，同分按编号排序。测试用 [SDL_PushEvent](https://wiki.libsdl.org/SDL2/SDL_PushEvent) 经过实际输入路径。`spectator` 在 16 名 Bot 的死斗里测试数字键、左右 Alt、0 和把 `slot5` 改绑到 P。两档录像中观察目标依次为 2、3、11、14、10、5、15。未核对旧版界面的所有排序组合。

## 3 月的实体遮挡与比分

- [3 月 13 日公告](https://blog.counter-strike.net/fi/2019/03/23517/)和[社区反馈](https://www.reddit.com/r/GlobalOffensive/comments/b0t5l3/)涉及开门后的雷达。Nuke B 的门已经打开时，旧射线仍在 24% 处命中只遮光的隐藏刷体。雷达改用现有可见性掩码，保留实体门、碎屑和烟雾检查。
- `doors` 将敌人和 C4 放在门内，两档录像都依次出现关门隐藏、开门可见和 Zeus 击杀。第一次隔门开火未击杀。再次关门后烟雾弹留在投掷侧，实际起烟位置和预览相差不到 0.1 单位。参见 [3 月 19 日](https://steamdb.info/patchnotes/3662444/)和 [3 月 28 日](https://blog.counter-strike.net/2019/03/23732/)。这里验证了闭门常见路径，未重现公告中罕见的穿门条件。
- [本机地图订阅](../../../game/client/cstrike15/cs_gamestate_integration.cpp) 复用 KeyValues、仓库内的 [nlohmann/json 3.7.3](https://github.com/nlohmann/json/tree/v3.7.3) 和记分板败局档位。字段对应[社区 GSI 结构](https://github.com/Counter-Strike-HUD/gsi-documentation/blob/main/STRUCTURE.md)。回合数和队伍比分来自不同网络实体，旧录包一度同时给出第 1 回合、新档位及 0 比 0。竞技模式比分未同步时最多等 1 秒，这是本地为平局和恢复备份所设的等待上限。
- 复测依次得到 0 比 0、1 比 0、2 比 0、2 比 1。CT 和 T 的 `consecutive_round_losses` 依次为 (1,1)、(0,2)、(0,3)、(1,2)。这几个值表示开局和胜负变化后的奖励档位。校验器还会逐包检查这三轮歼灭局的回合数与双方总分。

## 5 月至 9 月的投掷物

依据 [5 月 7 日更新](https://blog.counter-strike.net/category/updates/page/32/)、[社区复现](https://www.reddit.com/r/GlobalOffensive/comments/blknub/)和 [9 月 25 日更新](https://blog.counter-strike.net/bg/2019/09/25642/)。燃烧瓶接触天空时反弹，定时爆炸向下探测到天空则走空爆清理。练习预览跟随服务端约 0.2 秒一次的引信检查。

`sky` 的第一投采用默认参数，预览和录像末位置的高度相差 0.28 和 0.41 单位。第二投仅在测试副本设置重力 200、引信 3 秒以触及天空，两档均在 3.078 秒清除，无地火，高度偏差为 5.69 和 8.58 单位。录像的最后采样可能早于销毁时刻。向下探测碰到天空的特殊几何条件还未单独触发。`field` 复测了常规地火、HE 自伤、烟雾与两次跳蹲。

### 7 月 31 日的 TAG 切换

[Valve 更新记录](https://blog.counter-strike.net/page/8/?s=server)、[社区整理](https://steamcommunity.com/sharedfiles/filedetails/?id=2283801972)和[当天发行物品表](https://github.com/SteamTracking/GameTracking-CS2/blob/40329b9072e9f8ce70ff7c10dfda84df5c32adc8/csgo/scripts/items/items_game.txt#L22842-L22848)对应同一问题。原有转换器只填写投掷物大槽，导致多个物品都使用默认顺序 0。现在[按物品表转换](../../../game/shared/cstrike15/cs_weapon_parse.cpp)合法的 `item_gear_slot_position`。复用 [Source SDK 的 bucket_position](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/weapon_parse.cpp) 和现有切换逻辑。HE、烟雾弹和感应雷的顺序值分别为 0、2 和 5。未实现雪球实体。

`cycle` 在经典死斗内用测试命令发放三种投掷物，不改默认装备。原录像中三个实体均在背包，连续七次按 4 只切到 HE。修复后，两档测试均从刀开始，依次切到 HE、烟雾弹、TAG，重复一遍后回到 HE。检查器使用网络类名 `CSensorGrenade` 识别 TAG。

### 9 月 25 日的死斗破障

按[官方说明](https://blog.counter-strike.net/category/updates/page/27/)和[社区记录](https://www.reddit.com/r/csgo/comments/d9awrm/)验证普通路径上的可破坏物。`pane` 在临时地图中放入 3 点耐久的木板，只留一个同队 Bot，使用 `nav_mark` 和 `bot_goto_mark` 指定板后的导航区。64 和 128 tick 的录像都显示 Bot 的 Glock 弹匣减少，本地玩家没有开火，控制台确认木板实体消失。直接传送后 Bot 可能仍沿旧路线行走，因此测试在开始移动后重新指定目的地。复用了[既有障碍物检查](../../../game/server/cstrike15/bot/cs_bot_nav.cpp)，未改写 AI。没有覆盖持刀、重装、无路径或所有地图的特殊阻挡条件。

## 10 月至 12 月的日志和观战

- [10 月日志公告](https://blog.counter-strike.net/2019/10/25710/)和[发行版命令文本](https://github.com/SteamTracking/GameTracking-CS2/blob/b85f877e1b279f396458172b82319ff90a2e9cd7/csgo/bin/linux64/server_client_strings.txt)用于核对命令和参数顺序。每个接收端独立计算发送时间。实时与延迟的三条回合结束日志逐条匹配。配置为延迟 2 秒，64 tick 实测 2.044 到 2.157 秒，128 tick 为 1.990 到 1.991 秒。测试等待服务器报告新回合，避免连续两次清除同一方 Bot 时撞上五秒游戏时间的冷却。另一接收端响应 205 后收到重发，返回 410 后移除。
- [10 月 18 日公告](https://blog.counter-strike.net/bg/2019/10/25956/)涉及 `fov_tv_debug`。RocketUI 构建复用现有 GOTV 漫游相机处理 `spec_mode`、`spec_goto` 和视角锁定。正值限 1 到 179 度，0 恢复原视角，这是本地的范围选择。同一暂停帧设为 45、110 和 0 后，与原图的平均通道差为 38.25、31.78 和 0.00。
- [12 月 9 日发行记录](https://steamdb.info/patchnotes/4302276/)、[发行差异](https://github.com/SteamTracking/GameTracking-CS2/commit/8ce0d64afe16452cac2e2f47abfbd2c9fc74c408)和[社区记录](https://www.reddit.com/r/GlobalOffensive/comments/e8jkmd/)对应删除声音调试命令。实机查询确认没有 `snd_debug_sleep`。

## 回归结果与边界

[录像检查器](../practicecheck/year2019/main.go)使用项目固定的 [demoinfocs-golang v3.3.0](https://github.com/markus-wa/demoinfocs-golang/tree/v3.3.0)。最终重放 16 组断言，来自 15 份不同的录像。64 tick 的破障和切雷共用一次录制，128 tick 分别运行。其余五个双档场景为叠人和低顶、拆包、观战、门、天空反弹。额外两组为 64 tick 的 `field` 和 `bot`，后者观察到三次 Bot 从 40 HP 自行用针恢复至 90 HP。两组 HTTP 报文与一组相机截图另行检查。

反例包括旧版切雷卡住、未打碎的木板、回合开始后才补入的死亡 Bot，以及比分滞后的旧 GSI 报文。对应检查均拒绝这些样本。Nuke 脚本现在只在回合开始前加入一名 T。部分地图加载时仍报告未识别 `point_worldtext`，这些测试未验收该实体的显示。

## 本机接收端

本机 GSI 和日志共用 [libcurl multi](https://curl.se/libcurl/c/curl_multi_perform.html)，逐帧轮询，禁用代理，不跟随重定向。GSI 默认关闭。需要时可在 `csgo/cfg/gamestate_integration_local.cfg` 写入以下配置，随后重新加载地图。

```text
"LocalMatch"
{
    "uri" "http://127.0.0.1:3000/map"
    "timeout" "2"
    "buffer" "0.1"
    "throttle" "0.1"
    "heartbeat" "2"
    "data" { "map" "1" }
}
```

本次支持本地竞技和经典死斗的 `map` 及可选 `auth`，仅接受显式端口的 IPv4 回环 HTTP 地址。未提供全量玩家、武器和事件订阅。HTTP 日志使用 `logaddress_add_http_delayed 2 "http://127.0.0.1:3000/log"`，参数 2 表示两秒。远端日志仍走已有 SteamHTTP 路径，未做远端联调。

## 复现

按[基础模式说明](../PRACTICE.md)准备客户端与本地资源。在 MacStrike 的 `src/` 目录下顺序运行，最后一项需要按[首批复测命令](../PORT-2019.md#复测)生成的 GOTV 录像。测试产物保留在各场景输出目录，含 `trace.dem`、`console.log`、HTTP 的 `posts.json` 或相机截图。

```sh
py=build-client-arm64/pano-tools/bin/python
out=build-client-arm64/practice-tests/port19-recheck
for rate in 64 128
do
    for name in hull defuse spectator doors sky cycle pane
    do
        "$py" tools/panorama/test_year2019.py ../game "$out/$name$rate" "$name" --rate "$rate" || exit 1
    done
    "$py" tools/panorama/test_year2019_http.py ../game "$out/http$rate" --rate "$rate" || exit 1
done
"$py" tools/panorama/test_year2019_camera.py ../game "$out/camera" "$out/economy/trace.dem"
```

# 离线竞技与经典死斗

范围为原生 macOS 客户端的本地练习。菜单固定使用长局竞技和经典死斗，不提供短局、团队死斗或自由混战选项。验收地图为 Dust II。

2019 年的逐版核对、原生录像测试和可选武器快照见[移植记录](PORT-2019.md)。

## 版本依据

下表的提交来自 SteamTracking 对发行文件的记录。它们能确认配置、默认值和帮助文本。Valve 内部 C++ 提交没有公开，分支位置和判断顺序依据本项目已有的调用链确定。

| 版本 | 可核对的发行内容 | 对应实现 |
| --- | --- | --- |
| 2017 年 Hydra | [更新差异](https://github.com/SteamTracking/GameTracking-CS2/commit/2caa0b2c044edce2ffa8dfc38e779b95becc2049)把死斗免费护甲改为 2。[爆头模式](https://github.com/SteamTracking/GameTracking-CS2/blob/2caa0b2c044edce2ffa8dfc38e779b95becc2049/csgo/cfg/op08_headshots.cfg)把免费档、购买上限都从 2 改为 1。[重甲模式](https://github.com/SteamTracking/GameTracking-CS2/blob/2caa0b2c044edce2ffa8dfc38e779b95becc2049/csgo/cfg/op08_heavy_assault_suit.cfg)单独开启重甲购买。 | 出生走原有的防弹衣或套装实体。普通购买检查放在客户端和服务端共用的 `CCSPlayer::CanAcquire`。重甲购买默认关闭，合作任务直接发放的逻辑保持不变。 |
| 2018 年 1.36.7.2 | [服务端帮助文本](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/bin/linux64/server_client_strings.txt#L11341-L11351)分别说明免费发放和购买上限。[竞技](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/cfg/gamemode_competitive.cfg)和[死斗](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/cfg/gamemode_deathmatch.cfg)都直接设置 10 人、fill。 | `mp_free_armor` 的 0、1、2 分别对应无甲、防弹衣、防弹衣加头盔。`mp_max_armor` 只限制购买，不扣除出生装。 |
| 2021 年 1.37.7.6 | [Valve 更新说明](https://store.steampowered.com/news/posts/?appids=730&enddate=1616112408&feed=steam_community_announcements)记录了线上竞技补人规则调整。[发行文件差异](https://github.com/SteamTracking/GameTracking-CS2/commit/1a4678289b5a035e2253233a6d52da84955604f8)将竞技练习的 10 人配置拆到 `exec_offline`。 | `GameTypes::ApplyConvarsForCurrentMode` 按声明顺序执行普通配置、离线配置和服务器覆盖。专服由 `CCSGameRules::IsPlayingOffline` 排除。没有移植线上掉线补人规则。 |
| 本机 Legacy 1.38.8.1 | [模式表](https://github.com/SteamTracking/GameTracking-CS2/blob/d80b24ab88ef01717b28d93a0a5b2f03c6a98a62/csgo/gamemodes.txt#L118-L120)和[难度表](https://github.com/SteamTracking/GameTracking-CS2/blob/d80b24ab88ef01717b28d93a0a5b2f03c6a98a62/csgo/gamemodes.txt#L6706-L6776)与本机文件一致。核对时仅统一换行符。 | 按 `cs_gameinterface.cpp` 既有离线路径设置 `game_online 0`，传入完整的 `custom_bot_difficulty`。所有模式配置加载后再应用难度预设。 |

本机发行包的 `layout/mainmenu_play.xml` 提供 0 到 5 六档 Bot，`scripts/mainmenu_play.js` 调用 `SetCustomBotDifficulty`。0 清空 Bot，1 保留人数且不开枪，2 到 5 对应难度 0 到 3。默认选择 3。长局竞技的 16 和经典死斗的 32 是 `scripts/util_gamemodeflags.js` 中各自的菜单选项，游戏类型和模式仍分别为 0/1、1/2。

死斗配置允许双方持续重生。`CCSBotManager::MaintainBotQuota` 在 `fill` 下对死斗持续计算在队人数，竞技保留开局 20 秒后的补人限制。

购买轮盘调用 `CCSPlayer::GetWeaponPrice`，与 `AttemptToBuyAssaultSuit` 使用同一价格。金额依据 `cs_weapon_parse.h` 的价格常量。余额、护甲、头盔、重甲、拆弹器或队伍变化时，轮盘刷新当前分类。购买请求携带 `WeaponIdAsString` 的短名，客户端按当前可买列表核对，避免列表重排后买到同一位置的其他装备。

`cs_autobuy.cpp` 登记了 `vest`、`vesthelm` 和 `heavyassaultsuit`。自动购买护甲和手动购买共用 `CanAcquire`，已有满防弹衣时仍可补头盔。Hydra 发行配置没有说明重甲开关和购买上限冲突时的处理顺序。考虑到 `item_assaultsuit.cpp` 发放重甲时也会发头盔，本项目要求购买重甲时同时满足 `mp_weapons_allow_heavyassaultsuit 1` 和 `mp_max_armor >= 2`。合作任务直接发放不受此限制。

## 回归测试

在 MacStrike 的 `src/` 目录下运行。需要已挂载的 Legacy 游戏文件、已生成的 Panorama 资源、Python 和 Pillow。录像校验使用独立的 Go 模块，固定使用 demoinfocs v3.3.0。

```sh
ninja -C build-client-arm64 client_client server_client matchmaking_client matchmaking_ds_client
python3 tools/panorama/build_runtime.py ../game/csgo --host-only
out="$PWD/build-client-arm64/practice-tests"
for mode in competitive deathmatch
do
    python3 tools/panorama/test_client.py ../game "$out/$mode" --practice "$mode" || exit 1
    (cd tools/panorama/practicecheck && go run . "$mode" "$out/$mode/$mode.dem") || exit 1
done
```

测试启动独立的游戏副本，故意传入 2 人、normal。通过原版菜单开图，选队前等待 10 个 Bot，加入 CT 后等待 1 名玩家和 9 个 Bot。客户端检查配置并录制第一人称 demo，Go 校验器读取真人玩家的生命值、护甲、头盔和余额。竞技共 14 组。下表为前 7 组，第 2 组通过轮盘购买，`source_helmet.png` 保留实际报价。其余 6 组依次尝试买套装和防弹衣。

| 免费档 / 购买上限 | 出生装备 | 购买后装备 | 实扣 |
| --- | --- | --- | ---: |
| 0 / 2 | 无 | 100 甲和头盔 | 1000 |
| 1 / 2 | 100 甲 | 100 甲和头盔 | 350 |
| 2 / 2 | 100 甲和头盔 | 不变 | 0 |
| 0 / 0 | 无 | 无 | 0 |
| 0 / 1 | 无 | 100 甲 | 650 |
| 1 / 1 | 100 甲 | 不变 | 0 |
| 2 / 0 | 100 甲和头盔 | 不变 | 0 |

- 第 8、9 组在同一次打开轮盘期间先买防弹衣再补头盔。禁用电击枪时余额从 1000 降至 350 再归零，启用时从 16000 降至 15350 再到 15000。录像逐次校验装备和扣款，`source_upgrade_1000.png` 和 `source_upgrade_16000.png` 保留补购前的报价。
- 第 10 组出生有防弹衣，将 `cl_autobuy` 设为 `vesthelm` 后执行 `autobuy` 补头盔，实扣 350。
- 第 11 至 14 组依次测试重甲开关和购买上限的组合 0/2、1/0、1/1、1/2。前三组直接向服务端请求购买，装备和余额保持不变。最后一组通过轮盘买入，得到 200 甲和头盔，实扣 1250。

死斗在玩家死亡前后分别检查 100 生命、100 甲和头盔。录像结束后再等 23 秒，将总人数调至 6。真人在队、转观察者、重新入队时应依次有 5、6、5 个 Bot。恢复总人数 10 后应有 9 个 Bot。人数以 `console.log` 中的 `status` 回报为准。

额外实测中，专服即使传入 `game_online 0` 也只执行竞技常规配置，得到 1 / competitive。离线竞技的 `gamemode_competitive_server.cfg` 可以将人数覆盖为 6，选择无 Bot 时难度表最终将人数清零。

另一次实测在隔离副本中换入了 [2018 年模式表](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/gamemodes.txt)、同期竞技和死斗配置。保留当前引擎、Dust II 和其他资源。将额外的离线文件设成可辨认的 4 人配置后，两个模式仍直接读到 10 / fill，免费护甲分别为 0 和 2。简单、困难预设分别读到难度 0 和 2。该测试只验证旧配置兼容性。

## 仍未覆盖

本轮只验证配置、人数、装备发放、购买和死斗重生。当前引擎加载本机配置时仍报告下列未注册项。

- 竞技的 `cash_team_bonus_shorthanded`、`mp_starting_losses`、`mp_technical_timeout_per_team`、`mp_technical_timeout_duration_s`。
- 死斗的 `mp_bot_ai_bt`、`sv_health_approach_enabled`、`healthshot_healthboost_time`、`sv_health_approach_speed`。

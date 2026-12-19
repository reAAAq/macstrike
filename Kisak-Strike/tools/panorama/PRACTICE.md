# 离线竞技与经典死斗

范围为原生 macOS 客户端的本地练习。菜单固定使用长局竞技和经典死斗，不提供短局、团队死斗或自由混战选项。验收地图为 Dust II。

## 版本依据

下表的提交来自 SteamTracking 对发行文件的记录。它们能确认配置、默认值和帮助文本。Valve 内部 C++ 提交没有公开，分支位置和判断顺序依据本项目已有的调用链确定。

| 版本 | 可核对的发行内容 | 对应实现 |
| --- | --- | --- |
| 2017 年 Hydra | [更新差异](https://github.com/SteamTracking/GameTracking-CS2/commit/2caa0b2c044edce2ffa8dfc38e779b95becc2049)把死斗免费护甲改为 2。[爆头模式](https://github.com/SteamTracking/GameTracking-CS2/blob/2caa0b2c044edce2ffa8dfc38e779b95becc2049/csgo/cfg/op08_headshots.cfg)把免费档、购买上限都从 2 改为 1。[重甲模式](https://github.com/SteamTracking/GameTracking-CS2/blob/2caa0b2c044edce2ffa8dfc38e779b95becc2049/csgo/cfg/op08_heavy_assault_suit.cfg)单独开启重甲购买。 | 出生走原有的防弹衣或套装实体。普通购买检查放在客户端和服务端共用的 `CCSPlayer::CanAcquire`。重甲购买默认关闭，合作任务直接发放的逻辑保持不变。 |
| 2018 年 1.36.7.2 | [服务端帮助文本](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/bin/linux64/server_client_strings.txt#L11341-L11351)分别说明免费发放和购买上限。[竞技](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/cfg/gamemode_competitive.cfg)和[死斗](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/cfg/gamemode_deathmatch.cfg)都直接设置 10 人、fill。 | `mp_free_armor` 的 0、1、2 分别对应无甲、防弹衣、防弹衣加头盔。`mp_max_armor` 只限制购买，不扣除出生装。 |
| 2021 年 1.37.7.6 | [Valve 更新说明](https://store.steampowered.com/news/posts/?appids=730&enddate=1616112408&feed=steam_community_announcements)记录了线上竞技补人规则调整。[发行文件差异](https://github.com/SteamTracking/GameTracking-CS2/commit/1a4678289b5a035e2253233a6d52da84955604f8)将竞技练习的 10 人配置拆到 `exec_offline`。 | `GameTypes::ApplyConvarsForCurrentMode` 按声明顺序执行普通配置、离线配置和服务器覆盖。专服由 `CCSGameRules::IsPlayingOffline` 排除。没有移植线上掉线补人规则。 |
| 本机 Legacy 1.38.8.1 | [模式表](https://github.com/SteamTracking/GameTracking-CS2/blob/d80b24ab88ef01717b28d93a0a5b2f03c6a98a62/csgo/gamemodes.txt#L118-L120)和[难度表](https://github.com/SteamTracking/GameTracking-CS2/blob/d80b24ab88ef01717b28d93a0a5b2f03c6a98a62/csgo/gamemodes.txt#L6706-L6776)与本机文件一致。核对时仅统一换行符。 | 按 `cs_gameinterface.cpp` 既有离线路径设置 `game_online 0`，传入完整的 `custom_bot_difficulty`。所有模式配置加载后再应用难度预设。 |

本机发行包的 `layout/mainmenu_play.xml` 提供 0 到 5 六档 Bot，`scripts/mainmenu_play.js` 调用 `SetCustomBotDifficulty`。0 清空 Bot，1 保留人数且不开枪，2 到 5 对应难度 0 到 3。默认选择 3。长局竞技的 16 和经典死斗的 32 是 `scripts/util_gamemodeflags.js` 中各自的菜单选项，游戏类型和模式仍分别为 0/1、1/2。

购买轮盘调用 `CCSPlayer::GetWeaponPrice`，与 `AttemptToBuyAssaultSuit` 使用同一价格。装备名称经 `weapon_csbase.cpp` 的 `GetWeaponAliasFromTranslated` 还原为 `cs_autobuy.cpp` 登记的 `vest` 和 `vesthelm`。金额依据 `cs_weapon_parse.h` 的价格常量。

## 回归测试

从仓库根目录运行。需要已挂载的 Legacy 游戏文件、已生成的 Panorama 资源、Python 和 Pillow。录像校验使用独立的 Go 模块，固定使用 demoinfocs v3.3.0。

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

测试启动独立的游戏副本，故意传入 2 人、normal。通过原版菜单开图，选队前等待 10 个 Bot，加入 CT 后等待 1 名玩家和 9 个 Bot。客户端检查配置并录制第一人称 demo，Go 校验器读取真人玩家的生命值、护甲、头盔和余额。竞技的第二组通过轮盘购买，`source_helmet.png` 保留实际报价。其他组依次尝试买套装和防弹衣。

| 免费档 / 购买上限 | 出生装备 | 购买后装备 | 实扣 |
| --- | --- | --- | ---: |
| 0 / 2 | 无 | 100 甲和头盔 | 1000 |
| 1 / 2 | 100 甲 | 100 甲和头盔 | 350 |
| 2 / 2 | 100 甲和头盔 | 不变 | 0 |
| 0 / 0 | 无 | 无 | 0 |
| 0 / 1 | 无 | 100 甲 | 650 |
| 1 / 1 | 100 甲 | 不变 | 0 |
| 2 / 0 | 100 甲和头盔 | 不变 | 0 |

死斗在玩家死亡前后分别检查 100 生命、100 甲和头盔。额外实测中，专服即使传入 `game_online 0` 也只执行竞技常规配置，得到 1 / competitive。离线竞技的 `gamemode_competitive_server.cfg` 可以将人数覆盖为 6，选择无 Bot 时难度表最终将人数清零。

另一次实测在隔离副本中换入了 [2018 年模式表](https://github.com/SteamTracking/GameTracking-CS2/blob/8628c4fedcd48655009478deb06182331510857b/csgo/gamemodes.txt)、同期竞技和死斗配置。保留当前引擎、Dust II 和其他资源。将额外的离线文件设成可辨认的 4 人配置后，两个模式仍直接读到 10 / fill，免费护甲分别为 0 和 2。简单、困难预设分别读到难度 0 和 2。该测试只验证旧配置兼容性。

## 仍未覆盖

本轮只验证配置、人数、装备发放、购买和死斗重生。当前引擎加载本机配置时仍报告下列未注册项。

- 竞技的 `cash_team_bonus_shorthanded`、`mp_starting_losses`、`mp_technical_timeout_per_team`、`mp_technical_timeout_duration_s`。
- 死斗的 `mp_bot_ai_bt`、`sv_health_approach_enabled`、`healthshot_healthboost_time`、`sv_health_approach_speed`。

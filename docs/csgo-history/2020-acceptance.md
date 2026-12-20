# 2020 年竞技与经典死斗验收

基准为 [Valve 公告及 40 个补丁号](patch-index-2020.md)和[客户端 1216](https://github.com/SteamTracking/GameTracking-CS2/tree/3c430e7b530cfea774fd4ca21cefbadb02737ed7)。本轮从 `77c3cbe5` 接续[已有实测](../../src/tools/panorama/PORT-2020.md)。目标是 macOS ARM64 对局运行和录像兼容。2023 年社区服、Steam 认证和 GC 服务单独验收。本地测试使用回环地址和私有游戏副本。

**结论**　本地竞技和经典死斗的 86 个检查步骤全部有通过记录。先运行各个单项，再对照完整清单补跑。两个击杀提示用例首次失败，修正测试后各连续通过两次。为避免端口冲突，补跑时使用了隔离的客户端副本和不同端口。仓库中的一键入口按顺序执行。验收不包含未发布的 Valve 源码、所有历史资源和平台后台。

## 核对表

| 项目 | 当前证据 | 仍需验证 |
|---|---|---|
| 年度配置 | 不替换安装文件。竞技 64 tick 为 10 个 Bot，关闭年度参数后为 1 个，服主覆盖后为 6 个。经典死斗 128 tick 为 10 个。两种菜单均以 10 个 Bot 开始，玩家入队后剩 9 个。竞技 14 回合护甲和余额通过，死斗重生恢复 100 血、100 甲和头盔 | 自定义服主脚本组合 |
| 音效 | [年末脚本](https://github.com/SteamTracking/GameTracking-CS2/blob/3c430e7b530cfea774fd4ca21cefbadb02737ed7/csgo/pak01_dir/scripts/game_sounds_footsteps.txt)与本机的 207 个脚步声脚本名相同。四组专服缺失脚步声预缓存警告均为 0。竞技 64 与死斗 128 均让同一玩家从 T 换到 CT，分别关闭和打开服务器脚步声。八段实录各混入 8 个音效，两队服装音效没有串用 | 真实硬件输出未测，混音用 SDL dummy |
| 语音 | [Xiph CELT 0.11.3](https://downloads.xiph.org/releases/celt/celt-0.11.3.tar.gz) 和项目已有四档封装逐帧对比。64 和 128 tick 均实测文件输入、三种拒绝路径和 440 Hz 回环 | 真实麦克风及历史二进制版本未核对。双客户端结果见下文 |
| 网络消息 | 引擎自带 protoc 编译 [6 份协议](https://github.com/SteamTracking/GameTracking-CS2/tree/3c430e7b530cfea774fd4ca21cefbadb02737ed7/Protobufs)。核验 2,221 条消息、枚举和字段记录。保留本地断线诊断 61。GC 9209 仅有数据结构 | 回合报告 |
| 实体与录像 | 两份原始录像均由 demoinfocs 完整解析，Mac 原生回放各跳转 8 次，实际到达偏差不超过 1 tick。12 月样本验证 8 个恢复点，6 月验证 4 个 | 其他旧地图和跨版本资源 |
| 武器、投掷物、C4 | 保留 8 项年度数值。两档 tick 都用 POV 确认 A/B 埋包点、生命周期、护甲、坠落、购买、死亡掉落、Zeus 耗尽后复购和 1 秒充电。HE 保留 4 秒，分别 256 和 512 tick。检查燃烧起点和爆炸粒子 | 全枪种弹道、其他地图遮挡、投手死亡分支 |
| 竞技和死斗 | 专服实测 64 和 128 tick 死斗，每次都有 12 个 Bot 移动超过 200 单位。竞技与死斗轮盘各验证 5 个事件及其对应实体与持有者，包括 3 个自身标点和 6 秒过期 | 鼠标手势、双真人旁观、纯净服异常文件 |
| Metal 与资源 | 竞技与死斗各检查四次 Uber Shaders 切换，同一张地图四次画面逐像素一致。13 个视频选项草稿、应用与回读通过。另有角色对比度、雾、材质缓存和纹理流送测试 | 多次换图、显存回收和性能 |
| 测试范围 | 86 个步骤已分批跑通。另核对 63 种非空测试组组合中列出的检查名 | 验收覆盖已列出的场景。未测源码行覆盖率，未在同一提交上一次性跑完所有步骤 |

## 死斗行为树

[年末主树](https://github.com/SteamTracking/GameTracking-CS2/blob/3c430e7b530cfea774fd4ca21cefbadb02737ed7/csgo/scripts/ai/deathmatch/bt_default.kv3)购买前等待 3 秒。项目原生购买状态另外等待 0.25 秒。修正前，移除武器后 8 个 Bot 都发起了购买，只有 3 个恢复装备。修正后，空手 Bot 在购买结束前不会被行为树提前切回攻击状态。

[定向测试](../../src/tools/panorama/test_year2020_decisions.py)通过私有地图输入施加 5 点燃烧伤害，再移除 8 个 Bot 的武器。两组都使用 16,000 资金和相同购买时长，仅切换 `mp_buy_during_immunity`。这些数值用于测试，年末[死斗配置](https://github.com/SteamTracking/GameTracking-CS2/blob/3c430e7b530cfea774fd4ca21cefbadb02737ed7/csgo/cfg/gamemode_deathmatch.cfg)保持原样。

| tick | 仅在保护期购买 | 避火移动次数 | 购买动作 | 实际重新获得装备 |
|---:|---|---:|---:|---:|
| 64 | 是 | 7 | 8 | 0 |
| 64 | 否 | 3 | 8 | 8 |
| 128 | 是 | 4 | 8 | 0 |
| 128 | 否 | 4 | 8 | 8 |

[独立检查器](../../src/tools/panorama/practicecheck/year2020/bots.go)逐人核对伤害、从有装备到无装备的变化和恢复时间。任何死亡均判失败。避火次数受出生位置、敌人及路线影响。

## 双客户端和炸弹标点

用本机两个独立客户端连接同一台回环专服。发送端输入合成的 440 Hz 单音，接收端在一份连续 POV 中切换阵营。统计收到的音频包只用来确认有无语音，包数随时序变化。

| 接收方状态 | 64 tick 语音包 | 128 tick 语音包 | 每档标点次数 |
|---|---:|---:|---:|
| 同队 | 45 | 45 | 1 |
| 仅允许好友和队伍语音 | 0 | 0 | 1 |
| 关闭限制 | 45 | 44 | 1 |
| 切换为对手 | 0 | 0 | 0 |

两次 [POV 检查](../../src/tools/panorama/practicecheck/year2020/peers.go)均能看到对方手里的 AK 和 AWP。同队时可见本场 AK 购买计数，对手端看不到本场 AWP 购买计数。两次都没有收到发送方的本回合私有购买计数。每段录像有 3 个队内事件和 3 个标记实体。

按 [12 月 4 日公告](https://blog.counter-strike.net/2020/12/31965/)处理已安放 C4。现有 C4 无碰撞，服务端用射线检测第一处遮挡物之前的模型包围盒，保留已安放炸弹和安放者的归属关系。两种 tick、两个包点均验证了图标名称和录像中的目标句柄。没有对照零售版选择边界。

[教学脚本](https://github.com/SteamTracking/GameTracking-CS2/blob/3c430e7b530cfea774fd4ca21cefbadb02737ed7/csgo/scripts/mod_lessons.txt)读取的 `entindex` 不在[同版事件表](https://github.com/SteamTracking/GameTracking-CS2/blob/3c430e7b530cfea774fd4ca21cefbadb02737ed7/csgo/pak01_dir/resource/modevents.res)的 `bomb_planted` 内。只在客户端有一个活跃、非休眠的 C4 时绑定提示。实体晚于事件到达时，最多等 1 秒再在本地处理该条教学提示，没有重新广播事件。1 秒上限为本项目选择。

## Metal

采用 [Valve 的设置与默认策略](https://blog.counter-strike.net/zh-hans/2020/10/31830/)，用 [Metal 函数常量](https://developer.apple.com/documentation/metal/using-function-specialization-to-build-pipeline-variants)实现本地的透明度测试管线。控制台 `mat_enable_uber_shaders` 取 -1 自动、0 按比较方式编译、1 共享。自动在 Intel GPU 关闭，其余开启。实测设备为 Apple Silicon，未测 Intel。运行 `mat_uber_shader_stats` 可查看已编译的两类管线数量。没有原版的完整 shader 变体源码，不能据此判断加速比例。

## 原始录像

使用 [demoinfocs 的公开样本仓库](https://gitlab.com/markus-wa/cs-demos-2/-/commit/eed5a000e11b6f0e23224e6ca43c492c76e761e0) 和 [v3.3.0 解析器](https://github.com/markus-wa/demoinfocs-golang/tree/v3.3.0)。只记录文件校验值和汇总。录像、账号和对局聊天不进入仓库。

| Dust II 样本 | 协议 | tick 速率 | 总 tick | 回合结束 | 击杀 | 类数 | 唯一表名 |
|---|---:|---:|---:|---:|---:|---:|---:|
| 6 月 30 日 POV | 13759 | 128 | 273907 | 30 | 219 | 283 | 466 |
| 12 月 5 日 GOTV | 13772 | 64 | 135352 | 24 | 180 | 284 | 478 |

- [regression-set.7z](https://gitlab.com/markus-wa/cs-demos-2/-/blob/eed5a000e11b6f0e23224e6ca43c492c76e761e0/regression-set.7z) 的 SHA-256 为 `bd3689dd1dea9dcff042f566d7e3bf293f095a42c38d182d888f5a8fcbaa3916`。
- `set/POV-dust2-faceit-game_6-30.dem` 的 SHA-256 为 `187c315f36f5ed79af913a0e36f17babfc0a4280791822dc9a90a48760a010dc`。
- `set/2020-12-05-operation-broken-fang-matchmaking.dem` 的 SHA-256 为 `a811bf69bb794f929b02d535e072e598350ed989c17d648a83b8dc2c1af2ffc5`。

初始本地专服录像有 251 个类和 396 张表。相对 12 月样本，少 33 个类和 82 张表。共有表中少 254 条属性，多 2 条，另有 10 条编码不同。属性条目包含展开的数组元素。类序号随注册表变化，回放按录像自己的序号和类名关联。

修正后竞技与经典死斗的 64、128 tick 四个专服样本均有 253 个类、425 张表。相对 12 月的 284 个类和 478 张表，仍欠 31 个类和 53 张表。共有表少 13 条属性，没有多余属性或同名属性编码差异。[逐项差异](2020-sendtable-gaps.json)包含回防、头号特训、特殊装备、选图和地图实体。这里的检查比较字段类型、位数、范围、标志及优先级。仍有 226 个类的编号不同，属性顺序和基线也不能据此认定一致。不能据此判断可以接入线上服务器。

[6 月样本](https://gitlab.com/markus-wa/cs-demos-2/-/commit/eed5a000e11b6f0e23224e6ca43c492c76e761e0)包含手套定义 5030、5032 和布章 4550。布章取自 [sticker_kits](https://github.com/SteamTracking/GameTracking-CS2/blob/3c430e7b530cfea774fd4ca21cefbadb02737ed7/csgo/scripts/items/items_game.txt)。装备挂接参考 [Valve SDK](https://github.com/ValveSoftware/source-sdk-2013/blob/20709ee1/src/game/shared/econ/econ_wearable.cpp)。本地空库存不会生成手套，未验证带真实库存的玩家登录和外观。默认开关另参考 [2020 年社区命令表](https://gist.github.com/eguven/779902f22124e5d69d1e76c138bbdfa2)。

## 复核记录

1. 逐版核对和独立解析。核对 79 次修订、40 个补丁号、两套生成的协议文件、9 份死斗脚本以及 42 类行为节点和感知器。检查了本轮提交中的来源链接。用原始数据确认重甲冷却可为负数、布章取自贴纸表、普通标点有 6 秒存续样本、致死伤害只累计实际扣血。原版 12 月样本 tick 9565 的 118 点伤害使该玩家回合计数增至 100。
2. 运行路径和异常分支。检查 Metal 队列对 UI 几何和纹理的持有、实体句柄清理、服务端购买计数与接收者、换队和客户端预测。修正耗尽电击枪切枪后的占位、等待标点过期的测试命令、坠落用例误读事件和时间轴选择。5 组录像表解析测试覆盖输入截断、类别冲突和未声明差异。检查了客户端与 GOTV 读基线前的空类处理。

3. 集成复核。对照 64、128 tick 和竞技、死斗的四份本地录像。四组都读取 17 项设置，逐项检查网络表和登记的差异。重跑年度参数、服主覆盖、两套原生菜单、真实历史录像跳转、双客户端和 Metal。回归发现并修正了三个问题，分别是已安放 C4 无法被射线选中、死斗 Bot 购买被攻击状态中断、击杀测试出现一枪两杀后配对错位。

### 第三轮的具体观测

- 最终常规死斗测试的 12 个 Bot 均移动超过 200 单位。64 tick 观察到 144 次射击、51 次命中、9 次击杀，128 tick 为 100 次射击、31 次命中、5 次击杀。另一个场景有两次 Bot 治疗。地图内子树清理和重载通过。
- 两种速率下，A、B 两处的教学目标编号均与炸弹标记一致。对手端隔离按前文的两客户端矩阵核查。手雷分别测试正常、投出后换队、投出后断开。诱饵弹打开开关后造成 4 点友伤。
- 竞技测试曾在 tick 296 开火却没有击杀，在 1950 一枪击杀两个目标，单看五个死亡事件无法发现错位。改为同一名目标，确认复活后放置。竞技和死斗都检查五次 AWP 开火的 tick、受害者、未开镜、致盲、穿烟及组合标志，距离均为 2.032 米。单靶初次复测时，五枪只打出三次击杀，原因是两次放置目标时 Bot 尚未复活。改为每枪前用 VScript 确认满血，再逐一核对同一目标的每枪与击杀 tick。
- 两种速率的普通死斗 GOTV 各只有一个原始完整帧，分别有 521、518 个增量帧。两份都从本地重建的检查点恢复，并在续播时通过位级比较。另测无效消息、个人视角和本地联机录像。
- 2019 年继承用例还覆盖投掷物切换、门遮挡、两次蹲跳和三种投掷物。持钳正常拆包为 5.062 秒。快速转身后重置进度，64、128 tick 实测分别为 7.125、7.062 秒。两个速率各三回合的 GSI 比分和连败档位通过。
- Nuke 竞技与 Dust II 死斗分别编译 164 和 149 条共享管线，8 和 6 条专用管线。两次流送失败数均为 0。静止画面检查覆盖墙后、无雾和烟雾条件。双声道 57 帧对应每声道 41,895 个采样，六声道 66 帧对应 48,510 个采样。

## 复现

已有游戏资源与原生构建时，运行[一键回归](../../scripts/test_csgo_2020.py)。默认串行执行所有组，首次读取固定的 GameTracking 版本需要网络。已有归档可追加 `--repo` 指定路径。默认从 `src/build-client-arm64/practice-tests/port20/fixtures` 读取两份录像。也可用 `--fixtures` 指向上文解压得到的 `set` 目录。脚本为每次运行新建目录，保留检查日志，遇到失败退出。不要上传含账号信息的原始录像或控制台日志。

```sh
python3 scripts/test_csgo_2020.py --list
python3 scripts/test_csgo_2020.py --suite audit
python3 scripts/test_csgo_2020.py
```

| 可重复传入的 `--suite` | 运行范围 |
|---|---|
| `audit` | 版本和协议、行为树、武器、CELT、HUD、界面及 Go 静态检查 |
| `servers` | 专服年度设置、BSP、Bot、四组模式与 tick、网络表对照和 GOTV 跳转，需要录像目录 |
| `play` | 从菜单开局、脚步声、轮盘、语音、实体、两客户端、拆包转身、友伤、赠枪与录制 |
| `render` | 设置、Metal 管线、材质、流送、雾、对比度和消息回放 |
| `demos` | 真实 2020 年录像的完整独立解析和原生跳转，需要录像目录 |
| `extended` | 兼容原有配置的菜单、旁观、标点、碰撞、击杀、HTTP 本地测试与 2019 年继承场景 |

### 单项检查

沿用[原有测试环境](../../src/tools/panorama/PORT-2020.md)。协议审计使用 Python 的 `google.protobuf` 和项目编译的 protobuf 2.5.0。从项目根目录运行。

```sh
b=src/build-client-arm64
py="$b/pano-tools/bin/python"
tools=src/tools/panorama
out="$b/practice-tests/port20"
protoc="$b/thirdparty/protobuf-2.5.0/cmake/protoc"
ninja -C "$b" -j8 voice_codec_test server_client client_client matchmaking_ds_client matchmaking_client engine_client
ctest --test-dir "$b" -R '^voice_celt$' --output-on-failure
"$py" -B scripts/verify_csgo_2020.py --interfaces --bot-dir game/csgo --protoc "$protoc"
"$py" "$tools/test_year2020_profile.py" game "$out/profile"
for rate in 64 128
do
  "$py" "$tools/test_year2020_voice.py" game "$out/voice$rate" --rate "$rate"
  "$py" "$tools/test_year2020_entities.py" game "$out/entities$rate" --rate "$rate"
  "$py" "$tools/test_year2020_bot.py" game "$out/bot$rate" --rate "$rate"
  "$py" "$tools/test_year2020_decisions.py" game "$out/buy$rate" --rate "$rate"
  "$py" "$tools/test_year2020_decisions.py" game "$out/restricted$rate" --rate "$rate" --restricted
  "$py" "$tools/test_year2020_peers.py" game "$out/peers$rate" --rate "$rate"
done
"$py" "$tools/test_year2020_steps.py" game "$out/steps64" --rate 64
"$py" "$tools/test_year2020_steps.py" game "$out/steps128" --rate 128 --deathmatch
"$py" "$tools/test_year2020_extra.py" game "$out/wheel64" wheel --rate 64
"$py" "$tools/test_year2020_extra.py" game "$out/wheel128" wheel_dm --rate 128
"$py" "$tools/test_year2020_real.py" game "$out/december" "$reference" --long
"$py" "$tools/test_year2020_real.py" game "$out/june" "$pov" --long
"$py" -B scripts/test_csgo_demo_tables.py
"$py" scripts/csgo_demo_tables.py --protoc "$protoc" "$reference" "$localdemo" --json "$out/diff.json" --known-gaps docs/csgo-history/2020-sendtable-gaps.json
```

用环境变量 `reference` 和 `pov` 指向 12 月和 6 月录像，`localdemo` 指向本机生成的 GOTV。列出差异并拒绝清单之外的新增缺口，追加 `--require 'DT_BasePlayer/m_hViewModel[]'` 可要求特定字段通过。

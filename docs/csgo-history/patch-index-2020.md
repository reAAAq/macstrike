# 2020 逐版核对

按公开补丁号合并同版本热修。每行链接指向该补丁的首次归档及对应时期的公告。不同平台可能跨日。所有归档链接和文件变更标记见[逐修订表](revisions-2020.csv)。第二列是客户端版本号，第四列是本项目的处理结果。

| 补丁 | 客户端修订 | 公告 | 竞技、经典死斗及引擎 |
|---|---|---|---|
| [1.37.3.6](https://github.com/SteamTracking/GameTracking-CS2/commit/a2e8bd6ed62644143f86be2e9c251e2853c62d8c) | 1044 | [Valve](https://blog.counter-strike.net/2020/01/27853/) | 录制音画对齐、环绕声。已测双声道和 5.1 WAV。踩踏图标与守护任务未移植。 |
| [1.37.3.7](https://github.com/SteamTracking/GameTracking-CS2/commit/62c8035a93a7a925856c76e3c1ebfb84ad081f79) | 1049 | [Valve](https://blog.counter-strike.net/2020/01/28044/) | 任务展示、道具和守护语音，未发现需要单独回填的基础模式规则。 |
| [1.37.3.8](https://github.com/SteamTracking/GameTracking-CS2/commit/888132b9c8b33be835b9b7567c07f35ce3e9949b) | 1050 | [Valve](https://blog.counter-strike.net/2020/01/28305/) | GOTV 广播信息容量、GSI 三项精度、观战掉落物轮廓。GSI 已实测。 |
| [1.37.3.9](https://github.com/SteamTracking/GameTracking-CS2/commit/b28f7794013340901edec162d44915c536b79650) | 1053、1054 | [Valve](https://blog.counter-strike.net/2020/02/28378/) | Bot 护盾行为和 Steam 语言选择。仅使用已有本地语言及 Bot 路径。 |
| [1.37.4.0](https://github.com/SteamTracking/GameTracking-CS2/commit/a2db3bf8f0fb08b8665702aa050872ca68d0203f) | 1056、1057、1058 | [Valve](https://blog.counter-strike.net/2020/02/28557/) | 本地静音玩家的名字、战队标识和头像处理。账号处罚依赖平台服务。 |
| [1.37.4.1](https://github.com/SteamTracking/GameTracking-CS2/commit/11bb5af6525856bf0a5ffa18945515f14d6037db) | 1063、1064、1066 | [Valve](https://blog.counter-strike.net/2020/02/28730/) | 默认帧率上限、AWP 蹲走、准星码。分享码导入导出已实测。保留本机购买界面。 |
| [1.37.4.2](https://github.com/SteamTracking/GameTracking-CS2/commit/150b1a392ca63379f78c2021dce843a96f50a614) | 1067 | [Valve](https://blog.counter-strike.net/2020/02/28792/) | 购买菜单数字键和指针居中选项。按键走 WebKit 及 RmlUi，指针居中只接 Mac 原生菜单。 |
| [1.37.4.3](https://github.com/SteamTracking/GameTracking-CS2/commit/089c326affaddb855ffe12685f160670bd9adf57) | 1077、1079 | [Valve](https://blog.counter-strike.net/2020/03/28864/) | 自杀处罚开关、观战拆包器变量名。材质参数预缓存未移植。 |
| [1.37.4.4](https://github.com/SteamTracking/GameTracking-CS2/commit/c30e818006fef8b83196d29ead4d9c4f0c9c2744) | 1081 | [Valve](https://blog.counter-strike.net/2020/03/29036/) | 合作任务重生和勋章资源。不涉及两种基础模式。 |
| [1.37.4.5](https://github.com/SteamTracking/GameTracking-CS2/commit/dfd1a2b5437398e2010209c9933ebed742415434) | 1086、1087、1088 | [Valve](https://blog.counter-strike.net/2020/03/29160/) | 行为树缓存刷新，含对 BSP 内子树的实测。未移植完整行为树引擎。 |
| [1.37.4.6](https://github.com/SteamTracking/GameTracking-CS2/commit/7b3f687448014af149377517bf243b87e43ca9a2) | 1089、1090 | [Valve](https://blog.counter-strike.net/2020/03/29379/) | 网络警告限频见客户版本 1090。地图池沿用挂载资源。 |
| [1.37.4.7](https://github.com/SteamTracking/GameTracking-CS2/commit/365d610f41b9ad110b4f0a46dba93a8aff76ad5e) | 1092 | [Valve](https://blog.counter-strike.net/2020/04/29649/) | 步枪、手枪、冲锋枪数据调整，切枪精度和热身 Bot 通话。见武器表。 |
| [1.37.4.8](https://github.com/SteamTracking/GameTracking-CS2/commit/64e06346f92f59087188f16cf01640b1318cfba5) | 1095、1096、1097、1098 | [Valve](https://blog.counter-strike.net/2020/04/29707/) | 沙鹰跳跃顶点精度，分享码按玩家槽位同步。已测死斗 Bot 三档准星。双真人旁观和搭档地图未验收。 |
| [1.37.4.9](https://github.com/SteamTracking/GameTracking-CS2/commit/2e3749a1c04ba757c779db865d65297420a0e7dc) | 1099 | [Valve](https://blog.counter-strike.net/2020/04/29868/) | 地图雷达与资源调整。沿用 Legacy 地图。 |
| [1.37.5.0](https://github.com/SteamTracking/GameTracking-CS2/commit/ac8fe1bf563372c6ca03693576e601856639bcbb) | 1100 | [Valve](https://blog.counter-strike.net/2020/05/30002/) | 盲杀、穿烟、未开镜事件字段，负免疫时间。已测热身及 AWP 开镜、未开镜、致盲、烟雾和叠加击杀事件。 |
| [1.37.5.1](https://github.com/SteamTracking/GameTracking-CS2/commit/c800fdff40ed66d4043af7ce932bc15121f02680) | 1101 | 仅归档 | 新增纯净服缺失文件控制项，已接服务端报告检查。专服和客户端使用相同的 platform VPK 挂载顺序。 |
| [1.37.5.2](https://github.com/SteamTracking/GameTracking-CS2/commit/eaa718615526729f695f98abb15d51f19336ce51) | 1105、1106、1107 | [Valve](https://blog.counter-strike.net/2020/05/30068/) | 拾枪、台阶爆炸遮挡、闪光人质、Zeus、控制台通知、纯净服散文件开关。台阶算法是近似实现。 |
| [1.37.5.3](https://github.com/SteamTracking/GameTracking-CS2/commit/e40a2255597c41a65e8cbcc7796afff66cd5d4b8) | 1118、1119 | [Valve](https://blog.counter-strike.net/2020/05/30199/) | 爆炸击杀、冻结伤害和空中手雷碰撞。投掷起点和贴脚碰撞已调整，Nuke 实测两次贴脚投掷和一次关门反弹。 |
| [1.37.5.4](https://github.com/SteamTracking/GameTracking-CS2/commit/85f05f1d3fa0e1cfb9c11fe9df5a8affeb73e230) | 1120、1121、1122 | [Valve](https://blog.counter-strike.net/2020/06/30317/) | 每颗投掷物只结算一次直接撞击伤害。未扩展纹理流送。 |
| [1.37.5.5](https://github.com/SteamTracking/GameTracking-CS2/commit/d5e9079062882acb16b01282b9753dc3e8957819) | 1125、1126、1127 | [Valve](https://blog.counter-strike.net/2020/06/30359/) | 客户端字符串文件切换，纹理加载和地图调整。未复刻显卡侧改动。 |
| [1.37.5.6](https://github.com/SteamTracking/GameTracking-CS2/commit/425cc090f7e6e95734f06578aba884560b0ec782) | 1128 | [Valve](https://blog.counter-strike.net/2020/06/30458/) | 掉落 C4 物理文件从 2121 改为 1069 字节。挂载文件同尺寸，CRC 有差异。Metal 已实现静止角色对比度及设置开关，参数为本地取值，角色雾效减弱仍缺。 |
| [1.37.5.7](https://github.com/SteamTracking/GameTracking-CS2/commit/5994708ac38344d361f2b7411c3c107b96bea873) | 1129、1130、1131、1132 | [Valve](https://blog.counter-strike.net/2020/06/30522/) | 保留原有炸弹复位触发器。已用 Dust II 私有测试地图和录像确认回到原持有点。Steam 文本过滤未接入。 |
| [1.37.5.8](https://github.com/SteamTracking/GameTracking-CS2/commit/487f4696c4a7f9f114022753a0f5e0d225bd763f) | 1133、1135 | [Valve](https://blog.counter-strike.net/2020/06/30571/) | 烟雾对比度、音频设备选择与本地化。SDL 声道配置已修。烟雾遮挡时停用相交角色的对比度增强，已验证遮挡前后的画面。 |
| [1.37.5.9](https://github.com/SteamTracking/GameTracking-CS2/commit/1310e4e5aef30afaf82beb924f6fa99eb5d6049e) | 1141、1154、1156、1158、1163、1165 | [Valve](https://blog.counter-strike.net/2020/06/30600/) | 快速转身重置拆包，已测。7 月同补丁号内的 Trusted Mode 和外部模块限制未移植。 |
| [1.37.6.0](https://github.com/SteamTracking/GameTracking-CS2/commit/e7352074b9ff2b2301dfd763c15a135ae4f0bb3a) | 1171 | [Valve](https://blog.counter-strike.net/2020/07/30991/) | HE 离手后换队或断线按投掷时阵营结算，已用本机双进程专服和 GOTV 实测。实测诱饵弹默认无爆炸友伤，开启开关后才扣血。 |
| [1.37.6.1](https://github.com/SteamTracking/GameTracking-CS2/commit/cec3949e9ce4fc7f75779df0305df83449a6687a) | 1172、1173 | [Valve](https://blog.counter-strike.net/2020/07/31063/) | 压缩 VPK 与着色器资源。沿用挂载数据。 |
| [1.37.6.2](https://github.com/SteamTracking/GameTracking-CS2/commit/f26b4834f730d0530f682a426cf23171967eced8) | 1174 | [Valve](https://blog.counter-strike.net/2020/07/31071/) | 数字开头的域名和字幕开关。未单独验收 POV 回放性能。 |
| [1.37.6.3](https://github.com/SteamTracking/GameTracking-CS2/commit/bf57bf8d85d7519c796ababce4ce5442e3643674) | 1175 | [Valve](https://blog.counter-strike.net/2020/08/31269/) | 武器箱、地图和外观资源。保留本机资源。 |
| [1.37.6.4](https://github.com/SteamTracking/GameTracking-CS2/commit/be4b387d4e3dc644c1b1d7b8e7dacba1f2253931) | 1176 | [Valve](https://blog.counter-strike.net/2020/08/31374/) | RCON 异步连接、连接期间的地址约束。平台排队时间和组队信息未移植。 |
| [1.37.6.5](https://github.com/SteamTracking/GameTracking-CS2/commit/8b3bb95ca51cf55febd353abd2170af89e59e5fb) | 1177、1178 | [Valve](https://blog.counter-strike.net/2020/08/31476/) | 限制事件统计调试命令。教练自由镜头未验收。 |
| [1.37.6.6](https://github.com/SteamTracking/GameTracking-CS2/commit/14f389d9e452d89f80a7fdcd87337ca9da9c3dc2) | 1179 | [Valve](https://blog.counter-strike.net/2020/09/31532/) | 复用 GAME 搜索路径读取 BSP 内 Bot 子树。已验证加载与重载。用户名边界条件未复现。 |
| [1.37.6.7](https://github.com/SteamTracking/GameTracking-CS2/commit/bcb65386ebedb398e7f81bf6f314721132700f7e) | 1180 | [Valve](https://blog.counter-strike.net/2020/09/31601/) | 地图出生点及碰撞调整。沿用当前 BSP，未修改地图。 |
| [1.37.6.8](https://github.com/SteamTracking/GameTracking-CS2/commit/21a763adbee112eca5be614171fc238f526a3e2e) | 1181 | [Valve](https://blog.counter-strike.net/2020/09/31687/) | 自杀提示沿用现有分支，与 C4 击杀分开。没有可核对的详细说明时不推测内部修订。 |
| [1.37.6.9](https://github.com/SteamTracking/GameTracking-CS2/commit/537b508eb87d527df37e72921308b4bf4af802d9) | 1182 | 仅归档 | 1182 的 GC 协议和二进制字符串发生变化。缺乏足够资料确认对应的对局逻辑。 |
| [1.37.7.0](https://github.com/SteamTracking/GameTracking-CS2/commit/dd18f235b2b20bf35e6ae44d3c77ef32d9a6f079) | 1185、1187、1188、1189、1190、1193 | [Valve](https://blog.counter-strike.net/2020/10/31827/) | 播放时生成完整实体帧并保存两组实例基线。已测普通 GOTV 和个人视角录像的回退、前跳与续播。 |
| [1.37.7.1](https://github.com/SteamTracking/GameTracking-CS2/commit/edc31b9b2f888ba13b50890b3a2208ad054a96c3) | 1204 | [Valve](https://blog.counter-strike.net/2020/12/31908/) | 竞技 1v1 热身、标点、无线电、MVP。地图脚本完成分配。轮盘支持三页、每页八项及 45 个短语，其中 4 个带自动标点。支持解码消息 77–81，优先模式、回防玩法和完整回合报告未移植。 |
| [1.37.7.2](https://github.com/SteamTracking/GameTracking-CS2/commit/8d2874f0fd5132d8c1707d32515ef7e98ed51f7d) | 1205、1209、1210 | [Valve](https://blog.counter-strike.net/2020/12/31965/) | 场景标点显示目标武器和炸弹的图标。未单独验收旧版 Mirage、人物阴影或已安放 C4 的图标。 |
| [1.37.7.3](https://github.com/SteamTracking/GameTracking-CS2/commit/594b015258098ae7ddc8459e9845ea5da97f99f0) | 1211 | [Valve](https://blog.counter-strike.net/2020/12/32022/) | 非玩家物体上的标点通过模型局部坐标跟随转动，已测 Nuke 门。未接入行动商店或优先模式规则。 |
| [1.37.7.4](https://github.com/SteamTracking/GameTracking-CS2/commit/15f676c68de5bc8d489c0b6da5714096c656e8a1) | 1213、1214 | [Valve](https://blog.counter-strike.net/2020/12/32048/) | 普通和紧急标点已接雷达及场景投影，随准星距离淡出，已实测中心隐藏和超时。 |
| [1.37.7.5](https://github.com/SteamTracking/GameTracking-CS2/commit/039ae1c628747258dfde7b7db4486f13f1d6cd48) | 1215、1216 | [Valve](https://blog.counter-strike.net/2020/12/32146/) | 赠枪、Zeus 购买限制、击杀距离。已测同款和不同款赠枪、余额与超限拒绝。击杀距离已排除死亡镜头偏移。 |

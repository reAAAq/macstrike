"""Collect snapshots from a --source client run and optionally compare an older run."""
import argparse
from pathlib import Path
from shutil import copy2


PAUSE_ALIASES = {
    "source_controls.png": "legacy_controls.jpg",
    "source_pause.png": "legacy_pause.jpg",
    "source_pause_return.png": "legacy_pause_return.jpg",
}
MATCH = (
    ("legacy_scoreboard.jpg", "Tab 计分板", "左列显示比分与存活人数，中间是回合记录，左上角显示方形全图"),
    ("source_teamselectmenu.png", "选择阵营", "标题和人数对齐各自徽章，两侧名单随人数更新"),
    ("source_controls.png", "局内设置", "从暂停栏打开游戏设置，调整 HUD 和雷达"),
    ("source_ingame_video.png", "局内视频", "显示设备与窗口模式分列，向右拖动亮度滑块可调亮画面"),
    ("legacy_after.jpg", "竞技回合结束", "双方存活人数、死亡状态、回合胜方及下一回合连败补偿"),
    ("legacy_score_round.jpg", "保留圆形雷达", "关闭游戏设置里的“打开计分板时显示方形雷达”"),
    ("legacy_score_small.jpg", "小号 HUD 下的 Tab", "HUD 比例 0.60，计分板仍按窗口尺寸居中"),
    ("source_before_bots.png", "队员加入前", "同一次选边过程中，首个机器人加入后的名单"),
    ("legacy_purchase.jpg", "默认 HUD", "比例 0.85，购买 AUG 后的第一人称画面"),
    ("source_pause.png", "暂停菜单", "背景截取自当前对局"),
    ("legacy_compact.jpg", "紧凑 HUD", "比例 0.70，队伍人数移到底部"),
    ("legacy_large.jpg", "大号 HUD", "比例 0.95，雷达大小 1.30，浅蓝配色"),
    ("source_hud_edges.png", "HUD 边缘位置", "预览宽度 92%、高度 88% 的安全区"),
    ("legacy_compact_safe.jpg", "紧凑 HUD 与安全区", "计时器和双方存活人数同样从底边移入"),
    ("legacy_safearea.jpg", "缩进后的 HUD", "画面四边留空，准星仍在中心"),
    ("source_ingame_keyboard.png", "局内键鼠", "灵敏度和现有按键绑定"),
    ("source_ingame_controller.png", "局内手柄", "摇杆和控制器参数"),
    ("source_ingame_audio.png", "局内音频", "主音量和音乐设置"),
    ("source_pause_return.png", "返回暂停栏", "关闭设置后只有暂停菜单接收输入"),
)
SCREENS = (
    ("source_welcome.png", "首次启动", "旧版支持说明，确认后进入主菜单"),
    ("source_mainmenu.png", "主菜单", "新闻、离线提示和 CT 人物预览"),
    ("source_news.png", "离线新闻", "读取本地缓存，按 Esc 关闭"),
    ("source_quit.png", "退出确认", "取消后返回首页"),
    ("source_watch.png", "观战", "本地赛事记录、冠军队伍和前八名"),
    ("source_video.png", "视频设置", "当前渲染分辨率、画幅与显示模式"),
    ("source_desktop.png", "桌面全屏", "保留内屏模式，视频页显示游戏渲染分辨率"),
    ("source_controller.png", "控制器", "手柄选项与当前引擎数值"),
    ("source_settings.png", "游戏设置", "HUD 比例、颜色和队伍计分板"),
    ("source_audio.png", "音频设置", "音量百分比与音乐滑块"),
    ("source_keyboard.png", "键盘和鼠标", "显示当前绑定，未绑定项显示横线"),
    ("source_wingman.png", "搭档模式", "只列出本机安装的三张搭档模式地图"),
    ("source_play.png", "开始游戏", "选择休闲模式和 Mirage"),
    ("source_loadingscreen.png", "加载地图", "地图概览、模式说明和游戏提示"),
    ("source_budget.png", "余额不足", "只有 $800，选择 AUG 时显示差额"),
    ("source_buymenu.png", "购买菜单", "重开回合后持有 $16000"),
    ("source_rifles.png", "步枪", "CT 步枪分类和价格"),
    ("source_details.png", "武器预览", "选中 AUG，查看弹药和武器数据"),
    ("legacy_console.jpg", "开发者控制台", "退出暂停菜单后在游戏内打开控制台"),
    ("source_return.png", "回到主菜单", "断开本地对局后重新加载首页"),
)


def collect(source, output, before=None):
    optional = {"source_news.png", "source_welcome.png", "source_watch.png", "source_video.png",
                "source_controller.png", "source_wingman.png", "source_desktop.png", "legacy_console.jpg"}
    screens = []
    for filename, title, caption in MATCH:
        if filename == "source_hud_edges.png" and not (source / filename).is_file() and (source / "chrome_edges.png").is_file():
            filename, caption = "chrome_edges.png", "Chrome 布局测试 · 宽度 92%、高度 88%"
        if not (source / filename).is_file():
            filename = PAUSE_ALIASES.get(filename, filename)
        if (source / filename).is_file():
            screens.append((filename, title, caption if filename not in PAUSE_ALIASES.values() else "旧版局内菜单"))
    screens += [screen for screen in SCREENS if screen[0] not in optional
               or (source / screen[0]).is_file()]
    for filename, _, _ in screens:
        if not (source / filename).is_file():
            raise FileNotFoundError(source / filename)
    output.mkdir(parents=True, exist_ok=True)
    sections = []
    count = 0
    for index, (filename, title, caption) in enumerate(screens, 1):
        copy2(source / filename, output / filename)
        switch = ""
        old = filename
        if before and not (before / old).is_file():
            old = PAUSE_ALIASES.get(filename, filename)
        if before and (before / old).is_file():
            count += 1
            copy2(before / old, output / ("before_" + old))
            switch = (f'<button type="button" data-file="{filename}" data-before="before_{old}" aria-pressed="false" '
                      f'aria-label="{title}，切换修改前后画面">看修改前</button>')
        sections.append(
            f'<figure id="{Path(filename).stem}"><a href="{filename}"><img loading="lazy" src="{filename}" alt="{title}"></a>'
            f'<figcaption><div><b>{index:02}　{title}</b>　{caption}</div>{switch}</figcaption></figure>'
        )
    preview = any(name == "chrome_edges.png" for name, _, _ in screens)
    intro = f"共 {len(screens) - int(preview)} 张实机截图"
    if preview:
        intro += "和 1 张单独标注的浏览器预览"
    intro += "，点击可查看原图。"
    if count:
        intro += f"其中 {count} 组可切换到本机修改前的截图。截图来自多次对局，出生点、角色姿势和计时可能不同。"
    (output / "index.html").write_text("""<!doctype html>
<html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>CS:GO Legacy · 本地界面实测</title>
<style>
body{background:#111519;color:#f2f4f6;margin:4vw auto;padding:0 4vw;max-width:1400px;
     font:16px/1.6 system-ui,sans-serif}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,480px),1fr));gap:24px}
figure{margin:0;background:#1c2229;border-radius:8px;overflow:hidden}
figure:nth-child(-n+2),figure:target{grid-column:1/-1}figure{scroll-margin-top:1rem} img{width:100%;display:block;aspect-ratio:auto 8/5}
p,figcaption{color:#bac4ca} figcaption{padding:12px 16px;display:flex;align-items:center;
    justify-content:space-between;gap:1em} b{color:#fff}
button{cursor:pointer;white-space:nowrap;background:#263e54;color:#d6ebff;font:inherit;
    padding:5px 12px;border:1px solid #516e8b;border-radius:5px}
button[aria-pressed=true]{background:#594424;color:#ffe5b7;border-color:#af9149}
button:focus-visible,button:hover{outline:2px solid #d6ebff}
@media(max-width:600px){figcaption{flex-wrap:wrap}h1{font-size:24px}}
</style>
<h1>CS:GO Legacy · 本地界面实测</h1>
<p>离线对局 · Mirage · 游戏窗口使用 WebKit 显示菜单，HUD 画面由游戏引擎直接截取。</p>
<p>""" + intro + "</p><main>" + "\n".join(sections) + """</main>
<script>
for (const button of document.querySelectorAll('button')) {
    button.onclick = () => {
        const showOld = button.getAttribute('aria-pressed') === 'false';
        const link = button.closest('figure').querySelector('a');
        link.href = link.firstElementChild.src = showOld ? button.dataset.before : button.dataset.file;
        button.textContent = showOld ? '看修改后' : '看修改前';
        button.setAttribute('aria-pressed', String(showOld));
    };
}
</script></html>
""", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--before", type=Path, help="A previous capture directory with matching filenames")
    args = parser.parse_args()
    collect(args.source, args.output, args.before)

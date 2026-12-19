"""Collect the original UI snapshots from one complete --source client run."""
import argparse
from pathlib import Path
from shutil import copy2


SCREENS = (
    ("source_mainmenu.png", "主菜单", "新闻、离线提示和 CT 人物预览"),
    ("source_quit.png", "退出确认", "取消后返回首页"),
    ("source_settings.png", "设置", "部分本地选项已接入引擎"),
    ("source_play.png", "开始游戏", "选择休闲模式和 Mirage"),
    ("source_loadingscreen.png", "加载地图", "等待继续进入选队"),
    ("source_teamselectmenu.png", "选择阵营", "双方人物预览与队伍信息"),
    ("source_buymenu.png", "购买菜单", "CT 分类轮盘"),
    ("source_rifles.png", "步枪", "选择第一项 AUG"),
    ("legacy_purchase.jpg", "购买后", "游戏内第一人称视角与 HUD"),
    ("source_return.png", "回到主菜单", "断开本地对局后重新加载首页"),
)


def collect(source, output):
    for filename, _, _ in SCREENS:
        if not (source / filename).is_file():
            raise FileNotFoundError(source / filename)
    output.mkdir(parents=True, exist_ok=True)
    sections = []
    for index, (filename, title, caption) in enumerate(SCREENS, 1):
        copy2(source / filename, output / filename)
        sections.append(
            f'<figure><a href="{filename}"><img loading="lazy" src="{filename}" '
            f'alt="{title}"></a><figcaption><b>{index:02}　{title}</b>　{caption}</figcaption></figure>'
        )
    (output / "index.html").write_text("""<!doctype html>
<html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>CS:GO Legacy · 本地界面实测</title>
<style>
body{background:#111519;color:#f2f4f6;margin:4vw auto;padding:0 4vw;max-width:1400px;
     font:16px/1.6 system-ui,sans-serif}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,450px),1fr));gap:24px}
figure{margin:0;background:#1c2229;border-radius:8px;overflow:hidden}
figure:first-child{grid-column:1/-1} img{width:100%;display:block;aspect-ratio:8/5}
p,figcaption{color:#bac4ca} figcaption{padding:12px 16px} b{color:#fff}
</style>
<h1>CS:GO Legacy · 本地界面实测</h1>
<p>离线对局 · Mirage · 点击截图查看原图。菜单来自游戏窗口中的 WebKit 视图，购买后画面由游戏引擎截取。</p>
<main>""" + "\n".join(sections) + "</main></html>\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    collect(args.source, args.output)

"""Preserve RocketUI input and history while using the Legacy chat layout."""
import xml.etree.ElementTree as ET

from panel import binding, rem


@binding(None)
def hudchat(p):
    p.style.text = f"""
body {{ position: absolute; left: 1%; top: 79%; width: {rem(p.px('#ChatFG', 'width'))};
       height: 20%; font-family: Lato; color: #fff; overflow: hidden; pointer-events: none; }}
#hudchat {{ display: block; width: 100%; height: 100%; font-size: {rem(p.px('#ChatHistoryText', 'font-size'))}; }}
#chat_lines {{ display: block; height: 80%; overflow: hidden; font-effect: shadow(1px 1px #000c); }}
#chat_lines.expired {{ visibility: hidden; }}
.chat_line {{ display: block; font-weight: bold; line-height: 1.2; }}
.chat_line, .chat_message {{ color: #fff; font-effect: shadow(1px 1px #000); }}
.chat_username_server {{ color: #daf0ac; }}
.chat_username_friend {{ color: #b5d4ee; }}
.chat_username_foe {{ color: #ead18a; }}
#chat_input {{ display: block; width: 98%; height: 18%; visibility: hidden; color: #fff; background-color: #000b; }}
.open {{ background-color: #111924cc; pointer-events: auto; }}
.open #chat_input {{ visibility: visible; }}
.open #chat_lines {{ overflow-y: auto; }}
"""
    ET.SubElement(p.root, "div", id="chat_lines")
    ET.SubElement(p.root, "input", id="chat_input", type="text", name="chat_input", maxlength="127")

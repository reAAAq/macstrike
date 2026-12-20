"""Native first-person and observer checks for 2020 CS:GO."""
import argparse
import re
import subprocess
from pathlib import Path

from PIL import Image

from test_year2019 import Scenario, add_test_brush, run


class Observer(Scenario):
    def play(self, send, ready, game, output):
        super().play(send, ready, game, output)
        red = []
        for mode in range(3):
            with Image.open(output / f"style{mode}.jpg") as frame:
                x, y = frame.width // 2, frame.height // 2
                center = frame.crop((x - 50, y - 50, x + 50, y + 50))
                red.append(sum(r > 170 and g < 90 and b < 90 for r, g, b in center.getdata()))
        if red[0] < 200 or max(red[1:]) >= red[0] / 2:
            raise RuntimeError(f"Expected the red crosshair only in personal mode, got {red}")
        print(f"Observer crosshair red pixels by bot mode: {red}")

    def spectator(self, send):
        code = "CSGO-Cn37R-YE7vo-pLCAL-aURmZ-z6zkG"
        send(f"apply_crosshair_code {code}", 2)
        if code not in send("macstrike_crosshair_code 1"):
            raise RuntimeError("Share code did not return via the player resource")
        for slot in (0, 2, 999):
            if "unavailable" not in send(f"macstrike_crosshair_code {slot}"):
                raise RuntimeError("Invalid or bot slot has a share code")
        send("cl_crosshairstyle 4; cl_crosshairsize 12; cl_crosshairthickness 4; "
             "cl_crosshaircolor 0; cl_crosshairalpha 255; cl_crosshairusealpha 1; "
             "cl_crosshairgap 2; cl_crosshairdot 1", 2)
        own = re.search(r"CSGO-[-A-Za-z0-9]+", send("macstrike_crosshair_code"))[0]
        if own == code or own not in send("macstrike_crosshair_code 1"):
            raise RuntimeError("Crosshair edit did not replicate")
        send("mp_forcecamera 0; bot_quota_mode normal; bot_quota 16; mp_spectators_max 4")
        send("jointeam 1", 5)
        send("spec_mode 4", 1.5)
        for mode in (0, 2, 1):
            send(f"cl_observed_bot_crosshair {mode}", .6)
            send(f"jpeg style{mode} 100")
        if own not in send("macstrike_crosshair_code"):
            raise RuntimeError("Spectator overwrote local crosshair settings")


class Pings(Scenario):
    def play(self, send, ready, game, output):
        super().play(send, ready, game, output)
        centers = {}
        for name in ("hidden", "visible", "moved", "expired"):
            with Image.open(output / (name + ".jpg")) as frame:
                # Gate on the rendered urgent color near the horizon, away from the radar.
                width, height = frame.size
                band = frame.crop((0, height // 2 - 40, width, height // 2 + 8))
                xs = [i % width for i, (r, g, b) in enumerate(band.getdata())
                      if r > 220 and 100 < g < 180 and b < 154 and 0 < g - b < 66]
                if len(xs) >= 80:
                    centers[name] = round(sum(xs) / len(xs))
        if set(centers) != {"visible", "moved"} or abs(centers["visible"] - centers["moved"]) < 60:
            raise RuntimeError(f"Ping did not hide, follow the door and expire: {centers}")
        print(f"Urgent marker horizontal positions: {centers}")

    def doors(self, send):
        send("developer 1; net_graph 0; setpos 1091 -1011 -765; "
             "cl_ping_fade_distance 1; cl_ping_fade_deadzone 60", .8)
        send("setang 0 180 0")
        reply = send("player_ping; player_ping", .3)
        if re.findall(r"Team ping from slot [0-9]+, urgent ([01])", reply) != ["0", "1"]:
            raise RuntimeError(f"Expected normal and urgent pings: {reply[-500:]}")
        send("jpeg hidden 100", .3)
        send("setang 0 152 0", .35)
        send("jpeg visible 100", .35)
        send("ent_fire door_01 open", 1.15)
        send("jpeg moved 100", .5)
        send("ent_fire door_01 close", 3)
        send("jpeg expired 100")


class ItemPings(Scenario):
    def __init__(self, name, rate):
        super().__init__("items", rate)
        self.deathmatch = name == "items_dm"

    def play(self, send, ready, game, output):
        super().play(send, ready, game, output)
        widths = {}
        for name in ("ak47", "c4"):
            with Image.open(output / f"item_{name}.jpg") as frame:
                # At this angle the icon lies immediately above the diamond.
                band = frame.crop((370, 350, 488, 389))
                xs = [i % band.width for i, (r, g, b) in enumerate(band.getdata())
                      if r > 210 and g > 170 and r - b > 60]
                if len(xs) < 100:
                    raise RuntimeError(f"No visible {name} silhouette")
                widths[name] = max(xs) - min(xs) + 1
        if not (60 <= widths["ak47"] <= 80 and 12 <= widths["c4"] <= 28):
            raise RuntimeError(f"Incorrect ping silhouettes: {widths}")
        print(f"Ping icon widths: {widths}")

    def items(self, send):
        send("developer 1; net_graph 0; cl_mouseenable 0; cl_ping_fade_distance 1; "
             "mp_give_player_c4 0; mp_restartgame 1", 4)
        send("setpos -30 2200 -116", .8)
        for name, yaw in (("ak47", 0), ("c4", -40)):
            send(f"setang 30 {yaw} 0", .5)
            if self.deathmatch and name == "ak47":
                # Stock DM schedules unowned guns for deletion at spawn.
                # Exercise that path first, then keep just the fixture alive.
                if '"mp_death_drop_gun" = "0"' not in send("mp_death_drop_gun"):
                    raise RuntimeError("Expected stock deathmatch weapon cleanup")
                send("ent_create weapon_ak47", 1.5)
                send("setang 29 0 0", .25)
                if "equipment_ak47" in send("player_ping", .6):
                    raise RuntimeError("Unowned gun remained after DM cleanup")
                send("setang 30 0 0", .4)
                send("mp_death_drop_gun 1; ent_create weapon_ak47; mp_death_drop_gun 0", 1)
            else:
                send(f"ent_create weapon_{name}", 1)
            send(f"setang 29 {yaw} 0", .25)
            reply = send("player_ping", .4)
            if f"icon panorama/equipment_{name}.tga" not in reply:
                raise RuntimeError(f"Expected a {name} ping: {reply[-300:]}")
            send(f"setang 30 {yaw-25} 0", .5)
            send(f"jpeg item_{name} 100", .5)


class KillNotices(Scenario):
    def __init__(self, name, rate):
        super().__init__("notices", rate)
        self.deathmatch = name == "notices_dm"

    def play(self, send, ready, game, output):
        super().play(send, ready, game, output)
        subprocess.run(["go", "run", "./year2020", "notices", output / "trace.dem"],
                       cwd=Path(__file__).resolve().parent / "practicecheck", check=True)

    def notices(self, send):
        send("developer 1; weapon_accuracy_nospread 1; mp_respawn_on_death_t 1; "
             "mp_respawn_immunitytime 0; cl_mouseenable 0; net_graph 0; bot_dont_shoot 1; "
             "setpos 0 2200 -116", .7)
        send("setang 0 0 0; give weapon_awp", .8)
        send("use weapon_awp", 1.5)
        send('script ::noticeBot <- Entities.FindByClassname(null,"cs_bot")', .4)
        for shot in ("unscoped", "scoped", "blind", "smoke", "combined"):
            if shot == "blind":
                # Switch away from auto zoom before the next shot.
                send("slot3", .8)
                send("slot1", 1.5)
            if shot == "smoke":
                send("give weapon_smokegrenade", .8)
                send("slot8", 1.1)
                send("setang 89 90 0", .3)
                send("+attack2", .6)
                send("-attack2", 4)
                send("slot1", 1.5)
            send("setang 0 0 0", .3)
            # bot_place can select a dead player. Wait for this target
            # to respawn, including when a freeze panel delays the spawn.
            for _ in range(24):
                if "notice_hp=100" in send('script printl("notice_hp="+noticeBot.GetHealth())', .35):
                    break
            else:
                raise RuntimeError(f"Target not ready before {shot}")
            send("bot_place t", .7)
            if shot == "scoped":
                send("+attack2", .12)
                send("-attack2", .5)
            if shot in ("blind", "combined"):
                send("give weapon_flashbang", .6)
                send("slot7", 1.1)
                send("setang 65 25 0", .25)
                send("+attack2", .55)
                send("-attack2", .55)
                send("slot1; setang 0 0 0", 1.7)
            send("+attack", .18)
            send("-attack", 1.8)
            send(f"jpeg notice_{shot} 100", .3)


class Feet(Scenario):
    def play(self, send, ready, game, output):
        super().play(send, ready, game, output)
        subprocess.run(["go", "run", "./year2020", "feet", output / "trace.dem"],
                       cwd=Path(__file__).resolve().parent / "practicecheck", check=True)

    def doors(self, send):
        # A bot between the thrower and the closed Nuke B door. Aim just
        # inside the movement box, then repeat through the feet.
        send("developer 1; sv_infinite_ammo 1; setpos 1149 -1011 -765", .8)
        send("setang 0 180 0")
        send("bot_place t")
        send("give weapon_smokegrenade", 1.4)
        for y in (-997, -1011):
            send(f"setpos 1105 {y} -765", .7)
            send("setang 58 180 0; slot8", 1.2)
            send("+attack2", .75)
            send("cl_sim_grenade_trajectory 3")
            send("-attack2", 4.5)


class Wheel(Scenario):
    def __init__(self, name, rate):
        super().__init__("wheel", rate)
        self.deathmatch = name == "wheel_dm"

    def play(self, send, ready, game, output):
        super().play(send, ready, game, output)
        subprocess.run(["go", "run", "./year2020", "wheel", output / "trace.dem"],
                       cwd=Path(__file__).resolve().parent / "practicecheck", check=True)

    def wheel(self, send):
        send("developer 1; cl_mouseenable 0; player_ping_token_cooldown 60; "
             "cl_radial_radio_tab_0_text_1 #Chatwheel_smoke; setang 65 0 0")
        replies = []
        for tab in ("", "2", "3"):
            replies.append(send("+radialradio" + tab, .5))
            replies.append(send(f"jpeg wheel{tab or 1} 95", .45))
            replies.append(send("slot1", .55))
            replies.append(send("-radialradio" + tab, 1.6))
        send("cl_radial_radio_tab_0_text_1 invalid")
        replies.append(send("+radialradio; slot1; -radialradio"))
        replies.append(send("playerchatwheel CW.NeedSmoke #Chatwheel_fire"))
        replies.append(send("playerchatwheel CW.GoB #Chatwheel_bplan; "
                            "playerchatwheel CW.GoA #Chatwheel_aplan"))
        calls = re.findall(r"Chat wheel from slot 1: #Chatwheel_(\w+)", "".join(replies))
        if calls != ["smoke", "enemyspotted", "affirmative", "bplan"]:
            raise RuntimeError(f"Unexpected chat wheel selection or throttle: {calls}")
        print(f"Verified three tabs, invalid pairs and radio cooldown: {calls}")
        # Only enemyspotted in the three selections creates a marker. A direct
        # radio command is separate from the extra command sent by the wheel.
        def targets(text):
            return [int(i) for i in re.findall(r"Team ping from slot 1, urgent [01], icon [^\n]*?, target (\d+)", text)]

        aimed = targets("".join(replies))
        if len(aimed) != 1 or aimed[0] == 1:
            raise RuntimeError(f"Expected one aimed marker from the second tab: {aimed}")
        invalid = send("chatwheel_ping #Chatwheel_smoke; chatwheel_ping invalid; "
                       "chatwheel_ping #Chatwheel_followme extra; chatwheel_ping")
        if targets(invalid):
            raise RuntimeError("Unexpected marker for invalid wheel input")
        for token in ("followme", "onmyway", "rotatetome"):
            if targets(send(f"chatwheel_ping #Chatwheel_{token}", .7)) != [1]:
                raise RuntimeError(f"Expected a marker on the sender for {token}")
        last = targets(send("player_ping; chatwheel_ping #Chatwheel_followme", .8))
        if len(last) != 1 or last[0] == 1:
            raise RuntimeError(f"Expected exactly one remaining shared ping token: {last}")
        # Remain in the same round through the last marker's server-side expiry.
        send("echo waiting_for_ping_expiry", 6.2)
        print("Verified aimed and self markers, rejected invalid inputs and shared the five ping tokens")


class MapEntities(Scenario):
    def play(self, send, ready, game, output):
        super().play(send, ready, game, output)
        counts = []
        for name in ("sign", "updated"):
            with Image.open(output / (name + ".jpg")) as frame:
                pixels = list(frame.crop((420, 270, 860, 530)).getdata())
                counts.append((sum(r > 170 and b > 170 and g < 80 for r, g, b in pixels),
                               sum(g > 150 and r < 90 and b < 90 for r, g, b in pixels)))
        if counts[0][0] < 1500 or counts[1][1] < 600 or counts[1][0] > 30 or counts[1][1] >= counts[0][0]:
            raise RuntimeError(f"World text size/color failed to update: {counts}")
        print(f"World text magenta and green pixels: {counts}")
        subprocess.run(["go", "run", "./year2020", "entities", output / "trace.dem"],
                       cwd=Path(__file__).resolve().parent / "practicecheck", check=True)

    def prepare(self, game):
        add_test_brush(game, b"""
{
"classname" "point_worldtext"
"targetname" "test_sign"
"origin" "128 2232 -45"
"angles" "0 0 0"
"textsize" "16"
"color" "255 0 255"
"message" "BOMB"
}
{
"classname" "trigger_bomb_reset"
"targetname" "test_reset"
"model" "*22"
"origin" "75 2200 -78"
"angles" "90 0 0"
"StartDisabled" "0"
}
""")

    def hull(self, send):
        send("developer 1; mp_give_player_c4 0; mp_restartgame 1", 3)
        send("setpos 0 2200 -116", .75)
        send("setang 0 0 0")
        send("jpeg sign 100")
        send("ent_fire test_sign SetText TEST; ent_fire test_sign SetColor \"0 255 0\"; "
             "ent_fire test_sign SetTextSize 12", .7)
        send("jpeg updated 100")
        send("ent_dump test_reset; ent_dump test_sign")
        send("give weapon_c4", 1.5)
        send("slot5", 1.35)
        send("drop", .2)
        send("setpos -75 2200 -116", 1.5)
        send("ent_dump weapon_c4; setang 25 0 0")
        send("jpeg reset 100")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("case", choices=["observer", "pings", "entities", "wheel", "wheel_dm", "feet", "items", "items_dm", "notices", "notices_dm"])
    parser.add_argument("--rate", type=int, choices=[64, 128], default=64)
    args = parser.parse_args()
    source, out = args.game.resolve(), args.output.resolve()
    if source == out or source in out.parents:
        parser.error("Keep output outside the game directory")
    out.mkdir(exist_ok=True, parents=True)
    scenario, name = {"observer": (Observer, "spectator"), "pings": (Pings, "doors"),
                      "items": (ItemPings, "items"), "items_dm": (ItemPings, "items_dm"),
                      "notices": (KillNotices, "notices"), "notices_dm": (KillNotices, "notices_dm"),
                      "entities": (MapEntities, "hull"),
                      "wheel": (Wheel, "wheel"), "wheel_dm": (Wheel, "wheel_dm"),
                      "feet": (Feet, "doors")}[args.case]
    run(source, out, scenario=scenario(name, args.rate))

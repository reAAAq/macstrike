"""Two local clients, a loopback-only server and a synthetic voice input."""
import argparse
from array import array
import math
import re
from pathlib import Path
import shutil
import subprocess
import wave

from test_year2019 import Scenario, economy, run


class Peer(Scenario):
    movie_audio = True
    dedicated = True
    server_args = ("-macstrike2020",)

    def __init__(self, source, rate, second=False):
        super().__init__("peers", rate)
        self.source = source
        self.game_port = 27861 if second else 27851
        self.second = second

    def launch_args(self):
        return super().launch_args() + [
            "-macstrike2020", "+developer", "1", "+voice_forcemicrecord", "0",
            "+voice_inputfromfile", "1", "+voice_record_steam", "0", "+voice_vox", "0",
        ]

    def check(self, server, game, output):
        self.server = server
        server("net_usesocketsforloopback 1; sv_cheats 1; bot_quota_mode normal; bot_quota 0; bot_kick", .5)
        server("mp_limitteams 0; mp_autoteambalance 0; mp_autokick 0; mp_do_warmup_period 0; "
               "mp_warmup_end; mp_freezetime 0; mp_startmoney 16000; mp_buy_anywhere 1", .5)
        server("mp_buytime 180; mp_ignore_round_win_conditions 1; mp_give_player_c4 0; "
               "sv_alltalk 0; sv_talk_enemy_living 0; sv_talk_enemy_dead 0; sv_voiceenable 1", 1)
        run(self.source, output / "sender", scenario=self)
        server("quit", 3)

    def play(self, send, ready, game, output):
        send("net_usesocketsforloopback 1; snd_mute_losefocus 0; voice_enable 1; "
             "voice_loopback 0; voice_showincoming 1; cl_mute_all_but_friends_and_party 0", 1)
        send("connect 127.0.0.1:28841", 5)
        humans = 2 if self.second else 1
        for _ in range(90):
            status = send("status", .8)
            self.server("", .2)
            active = re.findall(r"^#\s+\d+\s+.*?\bactive\b", status, re.MULTILINE)
            # GOTV occupies a slot too. Do not count an incomplete status
            # response, or a loading client still marked as spawning.
            if ("map     : de_dust2" in status and f"{humans} humans" in status
                    and "spawning" not in status and len(active) == humans + 1):
                break
        else:
            raise RuntimeError(f"Client {humans} did not join isolated server")
        # A status reply may arrive before client signon has finished.
        send("rocket_continue; cl_mouseenable 0", 3)
        self.server("", .3)
        send("jointeam 2 1", 2)
        print("Local client joined", humans, flush=True)
        if self.second:
            self.exercise(send, game, output)
            return

        reply = send("voice_inputfromfile; sv_voicecodec; voice_vox", 1)
        if '"voice_inputfromfile" = "1"' not in reply or '"sv_voicecodec" = "vaudio_celt"' not in reply:
            raise RuntimeError("Need file-only CELT input")
        path = game / "voice_input.wav"
        if path.is_symlink():
            raise RuntimeError("Need private input file")
        rate = 22050
        samples = array("h", (int(8000 * math.sin(2 * math.pi * 440 * i / rate)) for i in range(rate)))
        with wave.open(str(path), "wb") as wav:
            wav.setparams((1, 2, rate, 0, "NONE", ""))
            wav.writeframes(samples.tobytes())
        listener = Peer(self.source, self.rate, True)
        listener.server, listener.transmit = self.server, send
        run(self.source, output.parent / "receiver", scenario=listener)

    def exercise(self, receive, game, output):
        self.server("mp_warmup_end; mp_restartgame 1", 5)
        self.transmit("setpos 0 2200 -116; setang 60 0 0", 1)
        receive("setpos -202 2140 -122; setang 0 0 0", 1)
        receive("record peers", 1.5)
        for phase in ("team", "muted", "restored", "opponent"):
            if phase == "opponent":
                receive("jointeam 3 1", 1)
                self.server("mp_restartgame 1", 5)
                self.transmit("setpos 0 2200 -116; setang 60 0 0", 1)
            muted = int(phase == "muted")
            receive(f"cl_mute_all_but_friends_and_party {muted}", 2.5)
            if phase == "team":
                self.transmit("buy ak47", .5)
            elif phase == "opponent":
                receive("setpos -202 2140 -122; setang 0 0 0", .7)
                self.transmit("buy awp", .5)
            receive("echo ready", .4)
            sent = self.transmit("player_ping; +voicerecord", 1.6)
            sent += self.transmit("-voicerecord", .4)
            result = receive("echo end", 1)
            packets = result.count("Received voice channel=")
            pings = result.count("Team ping from slot")
            print(phase, "voice packets", packets, "pings", pings, flush=True)
            if "Team ping from slot" not in sent:
                raise RuntimeError(f"{phase} sender did not create a marker")
            if (packets > 0) != (phase in ("team", "restored")):
                raise RuntimeError(f"Incorrect voice routing in {phase}")
            if pings != int(phase != "opponent"):
                raise RuntimeError(f"Incorrect marker routing in {phase}")

        # The competitive client defers stop in live rounds. A single POV
        # across the team switch also exercises cached recipient changes.
        receive("disconnect", 4)
        path = game / "csgo/peers.dem"
        if not path.exists() or path.stat().st_size <= 1072:
            raise RuntimeError("Missing final receiver POV")
        shutil.copyfile(path, output / path.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=(64, 128), default=64)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    economy(args.game.resolve(), out, args.rate, False, Peer(args.game.resolve(), args.rate))
    subprocess.run(["go", "run", "./year2020", "peers", out / "receiver/peers.dem"],
                   cwd=Path(__file__).resolve().parent / "practicecheck", check=True)

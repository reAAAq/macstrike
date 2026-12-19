"""Check local map data and delayed server logs against the same Dust II match."""
import argparse
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
import re
from pathlib import Path
import threading
import time

from test_year2019 import Scenario, run


class Receiver(BaseHTTPRequestHandler):
    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"])).decode()
        self.server.posts.append((time.monotonic(), self.path, dict(self.headers), body))
        count = sum(path == self.path for _, path, _, _ in self.server.posts)
        self.send_response((205 if count == 1 else 410) if self.path == "/reset" else 200)
        self.end_headers()

    def log_message(self, *args):
        pass


class Match(Scenario):
    def __init__(self, port, rate):
        super().__init__("integration", rate)
        self.url = f"http://127.0.0.1:{port}"

    def prepare(self, game):
        # test_client makes a private copy of cfg before calling prepare.
        cfg = game / "csgo/cfg/gamestate_integration_2019_test.cfg"
        cfg.write_text(f'''"Match"
{{
    "uri" "{self.url}/map"
    "timeout" "2"
    "buffer" "0.1"
    "throttle" "0.1"
    "heartbeat" "2"
    "auth" {{ "token" "test" }}
    "data" {{ "map" "1" "player_position" "1" "phase_countdowns" "1" }}
    "output" {{ "precision_position" "1" "precision_vector" "3" "precision_time" "2" }}
}}''')

    def integration(self, send):
        send("log on; sv_logecho 1; mp_round_restart_delay 5.5; mp_ignore_round_win_conditions 0; "
             "mp_autoteambalance 0; mp_limitteams 0")
        send(f'logaddress_add_http "{self.url}/live"')
        send(f'logaddress_add_http_delayed 2 "{self.url}/delayed"')
        send(f'logaddress_add_http "{self.url}/reset"; logaddress_list_http')

        def wait_for_round(reply):
            # CommitSuicide enforces five simulation seconds. A fixed wall
            # clock sleep can expire earlier on a slow client.
            deadline = time.monotonic() + 45
            while 'World triggered "Round_Start"' not in reply:
                if time.monotonic() >= deadline:
                    raise RuntimeError("Missing start of the next round")
                reply += send("status", .75)
            send("status", .75)

        wait_for_round(send("mp_restartgame 1", 1))
        for team in ("t", "t", "ct"):
            reply = send("bot_kill all " + team, .4)
            if team == "ct":
                reply += send("kill", .3)
            wait_for_round(reply)
        send("logaddress_list_http")
        send("logaddress_delall_http")


def verify(posts):
    states, reset = [], []
    saw_player = False
    logs = {"/live": [], "/delayed": []}
    for received, path, headers, body in posts:
        if path == "/map":
            message = json.loads(body)
            m = message["map"]
            if not re.fullmatch(r"\d+\.\d{2}", message["phase_countdowns"]["phase_ends_in"]):
                raise RuntimeError("Unexpected clock precision")
            if "player" in message:
                for key, digits in (("position", 1), ("forward", 3)):
                    values = message["player"][key].split(", ")
                    if len(values) != 3 or not all(re.fullmatch(rf"-?\d+\.\d{{{digits}}}", n) for n in values):
                        raise RuntimeError(f"Unexpected {key} precision: {values}")
                saw_player = True
            if (headers.get("Content-Type") != "application/json" or message.get("auth") != {"token": "test"}
                    or m["mode"] != "competitive" or m["name"] != "de_dust2"):
                raise RuntimeError(f"Unexpected map packet {message}")
            if m["phase"] == "live":
                # All three rounds end in an elimination, with no draws.
                if m["round"] != m["team_ct"]["score"] + m["team_t"]["score"]:
                    raise RuntimeError(f"Mixed rounds in a single GSI packet {m}")
                states.append(tuple(m["team_" + team][key] for team in ("ct", "t")
                                    for key in ("score", "consecutive_round_losses")))
        elif path == "/reset":
            reset.append(body)
        elif path in logs:
            if int(headers["X-Tick-Start"]) > int(headers["X-Tick-End"]):
                raise RuntimeError(f"Invalid tick range {headers}")
            for line in body.splitlines():
                if 'World triggered "Round_End"' in line:
                    logs[path].append((received, line))
    expected = [(0, 1, 0, 1), (1, 0, 0, 2), (2, 0, 0, 3), (2, 1, 1, 2)]
    if not saw_player:
        raise RuntimeError("No live player positions in GSI")
    stream = iter(states)
    if not all(state in stream for state in expected):
        raise RuntimeError(f"Missing GSI loss tiers in {states}")
    if len(reset) != 2 or not reset[0] or not reset[1].startswith(reset[0]):
        raise RuntimeError(f"Expected one replay after 205 and removal on 410, saw {len(reset)} requests")
    if any(len(rows) != 3 for rows in logs.values()):
        raise RuntimeError(f"Expected three rounds per stream, got {logs}")
    for live, delayed in zip(logs["/live"], logs["/delayed"]):
        gap = delayed[0] - live[0]
        print(f"{live[1]} delayed by {gap:.3f}s")
        if live[1] != delayed[1] or not 1.85 <= gap < 3.0:
            raise RuntimeError("Mismatched log data or delay")
    print("Verified GSI scores and loss tiers", expected)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rate", type=int, choices=(64, 128), default=64)
    args = parser.parse_args()
    source, output = args.game.resolve(), args.output.resolve()
    if source == output or source in output.parents:
        parser.error("Keep the test output outside the game")
    with HTTPServer(("127.0.0.1", 0), Receiver) as server:
        server.posts = []
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            run(source, output, scenario=Match(server.server_port, args.rate))
        finally:
            server.shutdown()
            (output / "posts.json").write_text(json.dumps(server.posts, indent=2))
        verify(server.posts)

"""Replay five archived wire layouts through the native demo and user message paths."""
import argparse
from pathlib import Path
import struct
import time

from test_year2019 import Scenario, run


# Synthetic values encoded by protoc against the 1204 GameTracking schemas.
# Keep the wire bytes independent of whatever schema is built into the client.
CASES = {
    77: ("RetakeUpdatePlayerCardList", "0801100210031806200128034804", "mvp_boost_extra_utility: 4"),
    78: ("RetakeUpdatePlayerCardSelection", "0805100118092002", "card_idx: 9"),
    79: ("RoundImpactScoreData",
         "0a08089423109c18182c12390d0000a8401035180320042a13080310091893808080808080102001"
         "28003001320208013a1308091093808080808080101840200228113001", "target_xuid: 9007199254741011"),
    80: ("CurrentRoundOdds", "082a", "odds: 42"),
    81: ("DeepStats",
         "0a4508914e1206080a100e18011a380a1c08914e108d808080808080106004700b9801db079002924e"
         "9002934e121830d7ffffffffffffffff01687c70efffffffffffffffff01", "event_data: -17"),
}


def user_message(number, payload):
    # svc_UserMessage (23), CSVCMsg_UserMessage fields msg_type and msg_data.
    # Every tag, length and type in this fixture is a one-byte varint.
    if number >= 128 or len(payload) + 4 >= 128:
        raise ValueError("Oversized test message")
    return bytes((23, len(payload) + 4, 8, number, 18, len(payload))) + payload


def sample(demo):
    if demo[:12] != b"HL2DEMO\0\x04\0\0\0":
        raise ValueError("Expected a protocol 4 Source demo")
    # Prepend to one ordinary gameplay packet. Keep command info, sequence
    # numbers, original payload and the entire signon region intact.
    pos = 1072
    while pos + 6 <= len(demo):
        cmd, tick, slot = struct.unpack_from("<BiB", demo, pos)
        pos += 6
        if cmd == 3:
            continue
        if cmd in (1, 2):
            pos += 152 + 8
        elif cmd in (5, 8):
            pos += 4
        elif cmd not in (4, 6, 9):
            break
        size, = struct.unpack_from("<I", demo, pos)
        if pos + 4 + size > len(demo):
            raise ValueError("Incomplete demo command")
        if cmd == 2 and tick >= 192 and slot == 0:
            # A malformed optional payload must not stop subsequent decoding.
            extra = user_message(80, b"\x08")
            extra += b"".join(user_message(i, bytes.fromhex(h)) for i, (_, h, _) in CASES.items())
            return demo[:pos] + struct.pack("<I", size + len(extra)) + extra + demo[pos + 4:]
        pos += 4 + size
    raise ValueError("No suitable gameplay packet in demo")


class Messages(Scenario):
    def __init__(self, demo):
        super().__init__("messages", 128)
        self.demo = sample(demo.read_bytes())

    def play(self, send, ready, game, output):
        ready(10)
        (game / "csgo/messages.dem").write_bytes(self.demo)
        log = send("developer 0; cl_show_usermessage 2; playdemo messages", 1)
        deadline = time.monotonic() + 60
        while time.monotonic() < deadline and "event_data: -17" not in log:
            log += send("demo_goto", .5)
        if "Invalid optional payload for 80" not in log:
            raise RuntimeError("Truncated sample was not diagnosed")
        for number, (name, data, field) in CASES.items():
            tag = f"DispatchUserMessage - CCSUsrMsg_{name}({number}) bytes: {len(bytes.fromhex(data))}"
            decoded = log.partition(tag)[2].partition("DispatchUserMessage - ")[0]
            if field not in decoded:
                raise RuntimeError(f"Missing {field} in {tag}")
            print(f"{number} {name} decoded")
        send("cl_show_usermessage 0; stopdemo")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("demo", type=Path, help="Dust II recording from the 128 tick contrast test")
    args = parser.parse_args()
    source, out = args.game.resolve(), args.output.resolve()
    if source == out or source in out.parents:
        parser.error("Keep output outside the game directory")
    out.mkdir(exist_ok=True, parents=True)
    run(source, out, scenario=Messages(args.demo))

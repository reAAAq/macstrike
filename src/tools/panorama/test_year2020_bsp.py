"""Check BSP-only KV3 reads and live cache invalidation on a private Dust II copy."""
import argparse
import io
import os
from pathlib import Path
import shutil
import struct
import tempfile
import zipfile

from test_year2019 import economy


class PackedTree:
    deathmatch = True
    tree = "scripts/ai/deathmatch/macstrike_probe.kv3"
    leaf = "scripts/ai/modules/macstrike_heal.kv3"

    def prepare(self, game):
        csgo = game / "csgo"
        if (csgo / self.tree).exists() or (csgo / self.leaf).exists():
            raise RuntimeError("Probe files must be absent from the loose search path")
        tree = (csgo / "scripts/ai/deathmatch/bt_default.kv3").read_bytes()
        leaf = (csgo / "scripts/ai/modules/bt_heal_if_needed.kv3").read_bytes()
        tree = tree.replace(b"scripts/ai/modules/bt_heal_if_needed.kv3", self.leaf.encode())
        leaf = leaf.replace(b"health_threshold = 60", b"health_threshold = 43")
        maps = csgo / "maps"
        if maps.is_symlink():
            source = maps.resolve()
            maps.unlink()
            maps.mkdir()
            for path in source.glob("de_dust2*"):
                (maps / path.name).symlink_to(path)
        if game.resolve() not in maps.resolve().parents:
            raise RuntimeError("BSP test needs a private maps directory")
        bsp = maps / "de_dust2.bsp"
        # Preserve the existing pak. Only the private copy points at the appended lump.
        with bsp.open("rb") as src, tempfile.NamedTemporaryFile(dir=maps, delete=False) as dest:
            if src.read(8) != struct.pack("<4si", b"VBSP", 21):
                raise RuntimeError("Expected Dust II BSP version 21")
            directory = 8 + 16 * 40
            src.seek(directory)
            offset, length = struct.unpack("<ii", src.read(8))
            src.seek(offset)
            pak = io.BytesIO(src.read(length))
            with zipfile.ZipFile(pak, "a") as archive:
                archive.writestr(self.tree, tree)
                archive.writestr(self.leaf, leaf)
            src.seek(0)
            shutil.copyfileobj(src, dest)
            pos = dest.tell()
            dest.write(pak.getbuffer())
            dest.seek(directory)
            dest.write(struct.pack("<ii", pos, len(pak.getbuffer())))
        os.replace(dest.name, bsp)

    def check(self, send, game, output):
        send("sv_cheats 1; bot_join_after_player 0; bot_quota_mode normal; bot_quota 4; bot_stop 0", 4)
        expected = b"Deathmatch HealIfNeeded: threshold 43"
        for command in ("mp_bot_ai_bt " + self.tree, "mp_bot_ai_bt_clear_cache"):
            reply = send(command, 3)
            if reply.count(expected) != 1:
                raise RuntimeError(f"Expected one fresh BSP read after {command}: {reply[-400:]}")
        print("BSP-only tree and subtree loaded, cleared and reloaded")
        send("quit", 3)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    economy(args.game.resolve(), out, 64, False, PackedTree())

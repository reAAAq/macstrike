"""Prepare local ItemPreviewPanel assets. Vertex skinning happens on the GPU."""
import base64
import io
import json
import re
import struct
from pathlib import Path

import numpy as np
from PIL import Image

from assets import Archive
from panel import publish
from studio import Animations, Studio, integer

AGENTS = {"ct": "ctm_sas", "t": "tm_phoenix"}
SIDEARMS = {"ct": "hkp2000", "t": "glock"}
RIFLES = {"ct": "m4a1", "t": "ak47"}
WEAPONS = {
    "ak47": ("rif_ak47", "ak"), "m4a1": ("rif_m4a1", "m4"), "aug": ("rif_aug", "aug"),
    "famas": ("rif_famas", "famas"), "galilar": ("rif_galilar", "galilar"),
    "ssg08": ("snip_ssg08", "ssg08"), "awp": ("snip_awp", "awp"), "scar20": ("snip_scar20", "scar"),
    "g3sg1": ("snip_g3sg1", "g3sg1"), "glock": ("pist_glock18", "glock"),
    "hkp2000": ("pist_hkp2000", "hkp2000"), "deagle": ("pist_deagle", "deagle"),
    "fiveseven": ("pist_fiveseven", "fiveseven"), "tec9": ("pist_tec9", "tec9"),
    "p250": ("pist_p250", "p250"), "nova": ("shot_nova", "nova"),
    **{k: ("smg_" + k, k) for k in ("p90", "mp7", "mp9", "ump45", "mp5sd", "bizon", "mac10")},
}


def encoded(b):
    return base64.b64encode(b).decode("ascii")


def texture(archive, vmt):
    text = archive.read(vmt).decode(errors="replace")
    path = re.search(r'(?i)\$basetexture"?\s+"?([^"\r\n\s]+)', text)[1].replace("\\", "/").lower()
    data = archive.read(f"materials/{path}.vtf")
    w, h = struct.unpack_from("<HH", data, 16)
    fmt = integer(data, 52)
    if data[:4] != b"VTF\0" or fmt not in (13, 14, 15) or max(w, h) > 8192:
        raise ValueError(f"Unsupported VTF {path}")
    # Single-frame, non-cubemap textures store the highest mip last.
    n = ((w+3)//4)*((h+3)//4)*(8 if fmt == 13 else 16)
    image = Image.frombytes("RGBA", (w, h), data[-n:], "bcn", fmt-12).convert("RGB")
    image.thumbnail((1024, 1024))
    buf = io.BytesIO()
    image.save(buf, "JPEG", quality=94, subsampling=0)
    return "data:image/jpeg;base64," + encoded(buf.getvalue())


class Preview:
    def __init__(self, archive, models):
        self.archive = archive
        self.models = models
        self.models.mkdir(exist_ok=True)
        self.cache = {}
        self.tracks = {}

    def mesh(self, name, stem):
        if name in self.cache:
            return self.cache[name]
        src = self.archive
        studio = Studio(src.read(stem+".mdl"))
        data, groups = studio.mesh(src.read(stem+".vvd"), src.read(stem+".dx90.vtx"))
        mats = list(studio.materials(src))
        indices = data[:, 3].astype(np.int32)
        bones = (indices[:, None] >> np.array([0, 8, 16])) & 255
        bones[data[:, :3] == 0] = 0
        used, mapped = np.unique(bones, return_inverse=True)
        # Remap to the actual weighted bones. Gun meshes often use only 2-5.
        data[:, 3] = mapped.reshape(-1, 3) @ np.array([1, 256, 65536])
        model = dict(source=stem+".mdl", vertices=encoded(data.tobytes()), bones=len(used), parts=[])
        for index, faces in groups:
            model["parts"].append(dict(triangles=encoded(faces.tobytes()), material=mats[index],
                                       albedo=texture(src, mats[index])))
        self.write(name, model)
        self.cache[name] = studio, used
        return studio, used

    def write(self, name, obj):
        js = "Preview.register(" + json.dumps(name) + "," + json.dumps(obj, separators=(",", ":")) + ");\n"
        publish(self.models / (name + ".js"), js.encode())

    def pose(self, team, action, gun, library, clip):
        actor = AGENTS[team]
        models = {actor: self.mesh(actor, "models/player/custom_player/legacy/" + actor),
                  gun: self.mesh(gun, "models/weapons/w_" + WEAPONS[gun][0])}
        fps, world = library.sample(clip)
        frames = {}
        for key, (studio, used) in models.items():
            skin = studio.skin(library, world)[:, used]
            if not np.isfinite(skin).all():
                raise ValueError(f"Invalid animation {clip}")
            frames[key] = encoded(skin.tobytes())
        name = team+"-"+action
        self.write(name, dict(fps=fps, count=len(world), clip=clip, frames=frames))
        self.tracks[name] = [actor, gun]

    def build(self):
        prefix = "models/player/custom_player/uiplayer/animset_uiplayer_"
        loadout = Animations(self.archive.read(prefix+"loadout.mdl"))
        buy = Animations(self.archive.read(prefix+"buymenu.mdl"))
        for team in AGENTS:
            pistol = SIDEARMS[team]
            self.pose(team, "idle", pistol, loadout,
                      "ct_loadout_pistol01_idle" if team == "ct" else "t_loadout_pistol_idle")
            self.pose(team, "confirm", pistol, loadout, team+"_teamselect_confirm01")
            self.pose(team, "rifle", RIFLES[team], loadout,
                      "ct_loadout_rifle_idle_handrepo_m4" if team == "ct" else "t_loadout_rifle02_idle")
            for weapon, (model, suffix) in WEAPONS.items():
                clip = next((k for k in buy.clips() if k.split("_0")[0] == team+"_buymenu_"+suffix), None)
                if clip and "models/weapons/w_"+model+".mdl" in self.archive.index:
                    self.pose(team, "buy-"+weapon, weapon, buy, clip)
        return dict(tracks=self.tracks, cameras=cameras(self.archive), sidearms=SIDEARMS)


def cameras(archive):
    result = {}
    for scene in ("teamselect", "mainmenu", "weaponinspect"):
        key = "resource/ui/econ/itemmodelpanelchar" + scene + ".res"
        source = archive.read(key).decode()
        def vectors(setting):
            return [list(map(float, text.strip("[]").split())) for text in
                    re.findall('"' + setting + r'"\s+"([^"]+)"', source)]
        presets = [{k: list(map(float, v.split())) for k, v in re.findall(r"(\w+)\[([^\]]+)\]", line)}
                   for line in re.findall(r'"camera_preset_add"\s+"([^"]+)', source)]
        result[key] = dict(presets=presets, fov=(vectors("root_camera_fov") or [[45]])[0][0],
                           ambient=(vectors("light_ambient") or [[.2]*3])[0])
    return result


if __name__ == "__main__":
    import sys
    src = Path(sys.argv[1])
    out = Path(sys.argv[2])
    out.mkdir(exist_ok=True, parents=True)
    print(len(Preview(Archive(src), out / "models").build()["tracks"]), "preview animations")

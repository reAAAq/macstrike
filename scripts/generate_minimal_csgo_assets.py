#!/usr/bin/env python3
"""
Clean-room open-source minimal CS:GO runtime fixture & VBSP v21 map generator.

Generates minimal valid text manifests (gameinfo.txt, steam.inf, GameModes.txt,
surfaceproperties, sound manifests) and a minimal binary Source VBSP v21 room
map (maps/test_arm64.bsp) so developers and CI can verify native arm64 BSP
loading, Bullet3 VPhysics collision initialization, entity spawning, and live
64/128-tick server simulation without requiring proprietary Steam VPKs.
"""

import os
import struct
import sys
from pathlib import Path


def build_vbsp_v21_box() -> bytes:
    """Construct a minimal valid Source VBSP v21 hollow room with solid floor."""
    HEADER_LUMPS = 64
    CONTENTS_SOLID = 0x1

    entities = (
        '{\n'
        '"classname" "worldspawn"\n'
        '"mapversion" "1"\n'
        '}\n'
        '{\n'
        '"classname" "info_player_terrorist"\n'
        '"origin" "0 0 64"\n'
        '"angles" "0 0 0"\n'
        '}\n'
        '{\n'
        '"classname" "info_player_counterterrorist"\n'
        '"origin" "128 0 64"\n'
        '"angles" "0 180 0"\n'
        '}\n\x00'
    ).encode("ascii")

    # 6 axial planes for solid floor brush [-512..512, -512..512, -64..0]
    # dplane_t: float normal[3], float dist, int32 type (0=X,1=Y,2=Z)
    planes = b"".join([
        struct.pack("<3ffi", 1.0, 0.0, 0.0, 512.0, 0),    # 0: +X = 512
        struct.pack("<3ffi", -1.0, 0.0, 0.0, 512.0, 0),   # 1: -X = 512 (x = -512)
        struct.pack("<3ffi", 0.0, 1.0, 0.0, 512.0, 1),    # 2: +Y = 512
        struct.pack("<3ffi", 0.0, -1.0, 0.0, 512.0, 1),   # 3: -Y = 512 (y = -512)
        struct.pack("<3ffi", 0.0, 0.0, 1.0, 0.0, 2),      # 4: +Z = 0   (floor top)
        struct.pack("<3ffi", 0.0, 0.0, -1.0, 64.0, 2),    # 5: -Z = 64  (z = -64)
    ])

    # LUMP_TEXDATA (2): dtexdata_t (32 bytes)
    texdata = struct.pack("<3f5i", 0.5, 0.5, 0.5, 0, 64, 64, 64, 64)

    # LUMP_TEXDATA_STRING_DATA (43) & TABLE (44)
    texstr_data = b"DEV/DEV_MEASUREGENERIC01\x00"
    texstr_table = struct.pack("<i", 0)

    # LUMP_TEXINFO (6): texinfo_t (72 bytes), flags=SURF_NOLIGHT (0x400)
    s_scale = 1.0 / 64.0
    l_scale = 1.0 / 64.0
    SURF_NOLIGHT = 0x0400
    texinfo = struct.pack(
        "<8f8fii",
        s_scale, 0.0, 0.0, 0.0,
        0.0, s_scale, 0.0, 0.0,
        l_scale, 0.0, 0.0, 0.0,
        0.0, l_scale, 0.0, 0.0,
        SURF_NOLIGHT, 0
    )

    # LUMP_VERTEXES (3): 4 floor corners at Z=0
    vertexes = b"".join([
        struct.pack("<3f", -512.0, -512.0, 0.0),
        struct.pack("<3f", 512.0, -512.0, 0.0),
        struct.pack("<3f", 512.0, 512.0, 0.0),
        struct.pack("<3f", -512.0, 512.0, 0.0),
    ])

    # LUMP_EDGES (12): dedge_t (uint16 v[2]), edge 0 dummy + 4 quad edges
    edges = b"".join([
        struct.pack("<2H", 0, 0),
        struct.pack("<2H", 0, 1),
        struct.pack("<2H", 1, 2),
        struct.pack("<2H", 2, 3),
        struct.pack("<2H", 3, 0),
    ])

    # LUMP_SURFEDGES (13): 4 int32
    surfedges = struct.pack("<4i", 1, 2, 3, 4)

    # LUMP_FACES (7): 1 dface_t (56 bytes)
    # unsigned short planenum; byte side; byte onNode; int firstedge;
    # short numedges; short texinfo; short dispinfo; short surfaceFogVolumeID;
    # byte styles[4]; int lightofs; float area; int LightmapMins[2]; int LightmapSize[2];
    # int origFace; unsigned short numPrims; unsigned short firstPrimID; unsigned int smoothingGroups;
    faces = struct.pack(
        "<HBBI4h4Bif2i2iiHHI",
        4, 0, 1, 0,
        4, 0, -1, -1,
        255, 255, 255, 255,
        -1, 1048576.0,
        -8, -8, 16, 16,
        0, 0, 0, 0
    )
    assert len(faces) == 56

    # LUMP_NODES (5): 1 dnode_t (32 bytes)
    # planenum=4 (+Z=0): front (>=0) -> leaf 1 (-2), back (<0) -> leaf 0 (-1, SOLID)
    nodes = struct.pack(
        "<i2i3h3hHHhH",
        4, -2, -1,
        -512, -512, -64,
        512, 512, 512,
        0, 1, 1, 0
    )
    assert len(nodes) == 32

    # LUMP_LEAFS (10, version=1 -> dleaf_t 32 bytes, no ambient cubes):
    # int contents; short cluster; short areaFlags; short mins[3]; short maxs[3];
    # uint16 firstleafface, numleaffaces, firstleafbrush, numleafbrushes; short leafWaterDataID; short pad;
    area_bits = 1  # area 1 in low 9 bits
    leaf0 = struct.pack(
        "<ihh3h3h4Hhh",
        CONTENTS_SOLID, -1, 0,
        -512, -512, -64,
        512, 512, 0,
        0, 0, 0, 1,
        -1, 0
    )
    leaf1 = struct.pack(
        "<ihh3h3h4Hhh",
        0, 0, area_bits,
        -512, -512, 0,
        512, 512, 512,
        0, 1, 0, 0,
        -1, 0
    )
    assert len(leaf0) == 32 and len(leaf1) == 32
    leafs = leaf0 + leaf1

    leaffaces = struct.pack("<H", 0)
    leafbrushes = struct.pack("<H", 0)

    # LUMP_BRUSHES (18): 1 dbrush_t (12 bytes: firstside, numsides, contents)
    brushes = struct.pack("<3i", 0, 6, CONTENTS_SOLID)

    # LUMP_BRUSHSIDES (19): 6 dbrushside_t (8 bytes: uint16 planenum, short texinfo, short dispinfo, short bevel)
    brushsides = b"".join(
        struct.pack("<H3h", p_idx, 0, -1, 0) for p_idx in range(6)
    )

    # LUMP_AREAS (20): 2 darea_t (8 bytes each: numareaportals, firstareaportal)
    areas = struct.pack("<2i2i", 0, 0, 0, 0)

    # LUMP_MODELS (14): 1 dmodel_t (48 bytes: mins[3], maxs[3], origin[3], headnode, firstface, numfaces)
    models = struct.pack(
        "<3f3f3f3i",
        -512.0, -512.0, -64.0,
        512.0, 512.0, 512.0,
        0.0, 0.0, 0.0,
        0, 0, 1
    )
    assert len(models) == 48

    lump_map = {
        0: (entities, 0),
        1: (planes, 0),
        2: (texdata, 0),
        3: (vertexes, 0),
        5: (nodes, 0),
        6: (texinfo, 0),
        7: (faces, 1),
        10: (leafs, 1),
        12: (edges, 0),
        13: (surfedges, 0),
        14: (models, 0),
        16: (leaffaces, 0),
        17: (leafbrushes, 0),
        18: (brushes, 0),
        19: (brushsides, 0),
        20: (areas, 0),
        43: (texstr_data, 0),
        44: (texstr_table, 0),
    }

    header_size = 4 + 4 + HEADER_LUMPS * 16 + 4
    body = bytearray()
    lump_entries = []
    for idx in range(HEADER_LUMPS):
        if idx in lump_map:
            data, ver = lump_map[idx]
            # 4-byte align lump offset
            while (header_size + len(body)) % 4 != 0:
                body.append(0)
            ofs = header_size + len(body)
            body.extend(data)
            lump_entries.append(struct.pack("<4i", ofs, len(data), ver, 0))
        else:
            lump_entries.append(struct.pack("<4i", 0, 0, 0, 0))

    header = struct.pack("<4si", b"VBSP", 21) + b"".join(lump_entries) + struct.pack("<i", 1)
    assert len(header) == header_size
    return header + bytes(body)


def build_minimal_error_mdl() -> tuple[bytes, bytes, bytes]:
    """Construct minimal valid clean-room studiohdr v49 error.mdl + .vvd + .dx90.vtx."""
    # studiohdr_t (408 bytes) + studiohdr2_t (256 bytes) = 664 bytes
    mdl = bytearray(664)
    checksum = 1
    struct.pack_into("<4sii", mdl, 0, b"IDST", 49, checksum)
    name = b"models/error.mdl\x00"
    mdl[12:12 + len(name)] = name
    struct.pack_into("<i", mdl, 76, len(mdl))  # length
    # hull_min/max & view_bbmin/max (offsets 104..152)
    struct.pack_into("<3f3f3f3f", mdl, 104,
                     -16.0, -16.0, 0.0, 16.0, 16.0, 72.0,
                     -16.0, -16.0, 0.0, 16.0, 16.0, 72.0)
    struct.pack_into("<i", mdl, 400, 408)  # studiohdr2index -> 408

    # vertexFileHeader_t (64 bytes): id='IDSV', version=4, checksum=1, numLODs=1
    vvd = bytearray(64)
    struct.pack_into("<4siii", vvd, 0, b"IDSV", 4, checksum, 1)
    struct.pack_into("<iiii", vvd, 48, 0, 64, 64, 64)

    # OptimizedModel::FileHeader_t (36 bytes): version=7
    vtx = struct.pack("<iiHHiiiiii", 7, 16, 3, 3, 3, checksum, 1, 0, 0, 36)
    assert len(vtx) == 36
    return bytes(mdl), bytes(vvd), vtx


def build_minimal_vtf() -> bytes:
    """Construct a minimal valid 4x4 RGBA8888 Source VTF v7.2 texture."""
    TEXTUREFLAGS_NOMIP = 0x0100
    TEXTUREFLAGS_NOLOD = 0x0200
    hdr = struct.pack(
        "<4s3i2HI2H4x3f4xfiBi2BH15x",
        b"VTF\x00", 7, 2, 80,
        4, 4, TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_NOLOD, 1, 0,
        0.15, 0.18, 0.22,
        1.0, 0, 1, -1, 0, 0, 1,
    )
    assert len(hdr) == 80
    pixels = b"\x24\x2c\x38\xff" * (4 * 4)
    return hdr + pixels


def write_if_missing(path: Path, content: str, force: bool = False) -> None:
    if path.exists() and not force:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


def main() -> None:
    root = Path(__file__).resolve().parent.parent
    csgo = root / "game" / "csgo"
    force = "--force" in sys.argv

    write_if_missing(csgo / "gameinfo.txt", '''"GameInfo"
{
\tgame\t"Counter-Strike: Global Offensive"
\ttitle\t"COUNTER-STRIKE'"
\ttitle2\t"GO"
\ttype\tmultiplayer_only
\tnomodels 1
\tnohimodel 1
\tnocrosshair 0

\tFileSystem
\t{
\t\tSteamAppId\t\t\t\t730
\t\tSearchPaths
\t\t{
\t\t\tgame+mod\t\t\tcsgo
\t\t\tgamebin\t\t\t\t|gameinfo_path|bin
\t\t\tGame\t\t\t\t|gameinfo_path|.
\t\t}
\t}
}
''', force)

    write_if_missing(csgo / "steam.inf", (
        "ClientVersion=2000500\n"
        "ServerVersion=2000500\n"
        "PatchVersion=1.38.7.9\n"
        "ProductName=csgo\n"
        "appID=730\n"
    ), force)

    write_if_missing(csgo / "GameModes.txt", '''"GameModes.txt"
{
\t"gameTypes"
\t{
\t\t"classic"
\t\t{
\t\t\t"value"\t"0"
\t\t\t"nameID"\t"#SFUI_GameTypeClassic"
\t\t\t"gameModes"
\t\t\t{
\t\t\t\t"casual"
\t\t\t\t{
\t\t\t\t\t"value"\t"0"
\t\t\t\t\t"nameID"\t"#SFUI_GameModeCasual"
\t\t\t\t\t"maxplayers"\t"20"
\t\t\t\t\t"mapgroupsMP"
\t\t\t\t\t{
\t\t\t\t\t\t"mg_active"\t"0"
\t\t\t\t\t}
\t\t\t\t}
\t\t\t\t"competitive"
\t\t\t\t{
\t\t\t\t\t"value"\t"1"
\t\t\t\t\t"nameID"\t"#SFUI_GameModeCompetitive"
\t\t\t\t\t"maxplayers"\t"10"
\t\t\t\t\t"mapgroupsMP"
\t\t\t\t\t{
\t\t\t\t\t\t"mg_active"\t"0"
\t\t\t\t\t}
\t\t\t\t}
\t\t\t}
\t\t}
\t}
\t"mapgroups"
\t{
\t\t"mg_active"
\t\t{
\t\t\t"name"\t"mg_active"
\t\t\t"maps"
\t\t\t{
\t\t\t\t"test_arm64"\t""
\t\t\t}
\t\t}
\t}
\t"maps"
\t{
\t\t"test_arm64"
\t\t{
\t\t\t"nameID"\t"test_arm64"
\t\t\t"imagename"\t"map-dust2-overall"
\t\t\t"default_game_type"\t"0"
\t\t\t"default_game_mode"\t"0"
\t\t}
\t}
}
''', force)

    write_if_missing(csgo / "scripts" / "game_sounds_manifest.txt", '''"game_sounds_manifest"
{
\t"precache_file"\t"scripts/game_sounds.txt"
}
''', force)

    write_if_missing(csgo / "scripts" / "game_sounds.txt", '''"Default.Null"
{
\t"channel"\t"CHAN_STATIC"
\t"volume"\t"0.0"
\t"soundlevel"\t"SNDLVL_NONE"
\t"wave"\t"common/null.wav"
}
''', force)

    write_if_missing(csgo / "scripts" / "surfaceproperties_manifest.txt", '''"surfaceproperties_manifest"
{
\t"file"\t"scripts/surfaceproperties.txt"
}
''', force)

    write_if_missing(csgo / "scripts" / "surfaceproperties.txt", '''"default"
{
\t"density"\t"2000"
\t"elasticity"\t"0.25"
\t"friction"\t"0.8"
\t"dampening"\t"0.0"
}
''', force)

    write_if_missing(csgo / "scripts" / "soundmixers.txt", '''"SoundMixers"
{
\t"Default_Mix"
\t{
\t\t"All"\t"1.0"
\t}
}
''', force)

    write_if_missing(csgo / "scripts" / "dsp_presets.txt", "// Minimal clean-room DSP presets\n", force)

    write_if_missing(csgo / "scripts" / "soundscapes_manifest.txt", '''"soundscapes_manifest"
{
}
''', force)

    write_if_missing(csgo / "particles" / "particles_manifest.txt", '''"particles_manifest"
{
}
''', force)

    write_if_missing(
        csgo / "scripts" / "vscripts" / "mapspawn.nut",
        'printl("[arm64-vscript] Squirrel 64-bit VM executed mapspawn.nut natively on Apple Silicon!");\n',
        force,
    )

    write_if_missing(csgo / "scripts" / "items" / "items_game.txt", '''"items_game"
{
\t"game_info"
\t{
\t\t"first_valid_class"\t"2"
\t\t"last_valid_class"\t"3"
\t\t"first_valid_item_slot"\t"0"
\t\t"last_valid_item_slot"\t"54"
\t\t"num_item_presets"\t"4"
\t}
\t"rarities" {}
\t"qualities" {}
\t"colors" {}
\t"graffiti_tints" {}
\t"prefabs" {}
\t"items" {}
\t"attributes" {}
\t"quest_definitions" {}
\t"campaign_definitions" {}
}
''', force)

    write_if_missing(csgo / "resource" / "serverevents.res", '''"serverevents"
{
\t"server_spawn"\t{ "hostname" "string" "address" "string" "port" "short" "game" "string" "mapname" "string" "maxplayers" "long" "os" "string" "dedicated" "bool" "password" "bool" }
\t"server_pre_shutdown"\t{ "reason" "string" }
\t"server_shutdown"\t{ "reason" "string" }
\t"server_cvar"\t{ "cvarname" "string" "cvarvalue" "string" }
\t"server_message"\t{ "text" "string" }
\t"server_addban"\t{ "name" "string" "userid" "short" "networkid" "string" "ip" "string" "duration" "string" "by" "string" "kicked" "bool" }
\t"server_removeban"\t{ "networkid" "string" "ip" "string" "by" "string" }
\t"player_connect"\t{ "name" "string" "index" "byte" "userid" "short" "networkid" "string" "address" "string" "bot" "byte" }
\t"player_info"\t{ "name" "string" "index" "byte" "userid" "short" "networkid" "string" "bot" "bool" }
\t"player_disconnect"\t{ "userid" "short" "reason" "string" "name" "string" "networkid" "string" "bot" "byte" }
\t"player_activate"\t{ "userid" "short" }
\t"player_say"\t{ "userid" "short" "text" "string" }
}
''', force)

    write_if_missing(csgo / "resource" / "hltvevents.res", '''"hltvevents"
{
\t"hltv_status"\t{ "clients" "long" "slots" "long" "proxies" "short" "master" "string" }
\t"hltv_cameraman"\t{ "index" "short" }
\t"hltv_rank_camera"\t{ "index" "byte" "rank" "float" "target" "short" }
\t"hltv_rank_entity"\t{ "index" "short" "rank" "float" "target" "short" }
\t"hltv_fixed"\t{ "posx" "long" "posy" "long" "posz" "long" "theta" "short" "phi" "short" "offset" "short" "fov" "float" "target" "short" }
\t"hltv_chase"\t{ "target1" "short" "target2" "short" "distance" "short" "theta" "short" "phi" "short" "inertia" "byte" "ineye" "byte" }
\t"hltv_message"\t{ "text" "string" }
\t"hltv_title"\t{ "text" "string" }
\t"hltv_chat"\t{ "text" "string" }
}
''', force)

    write_if_missing(csgo / "resource" / "replayevents.res", '''"replayevents"
{
\t"replay_status"\t{ "clients" "long" "slots" "long" }
}
''', force)

    write_if_missing(csgo / "resource" / "gameevents.res", '''"gameevents"
{
\t"team_info"\t{ "teamid" "byte" "teamname" "string" }
\t"team_score"\t{ "teamid" "byte" "score" "short" }
\t"player_team"\t{ "userid" "short" "team" "byte" "oldteam" "byte" "disconnect" "bool" "autoteam" "bool" "silent" "bool" "isbot" "bool" }
\t"player_class"\t{ "userid" "short" "class" "string" }
\t"player_death"\t{ "userid" "short" "attacker" "short" }
\t"player_hurt"\t{ "userid" "short" "attacker" "short" "health" "byte" }
\t"player_chat"\t{ "teamonly" "bool" "userid" "short" "text" "string" }
\t"player_score"\t{ "userid" "short" "kills" "short" "deaths" "short" "score" "short" }
\t"player_spawn"\t{ "userid" "short" }
\t"player_shoot"\t{ "userid" "short" "weapon" "byte" "mode" "byte" }
\t"player_use"\t{ "userid" "short" "entity" "short" }
\t"player_changename"\t{ "userid" "short" "oldname" "string" "newname" "string" }
\t"game_newmap"\t{ "mapname" "string" }
\t"game_start"\t{ "roundslimit" "long" "timelimit" "long" "fraglimit" "long" "objective" "string" }
\t"game_end"\t{ "winner" "byte" }
\t"round_start"\t{ "timelimit" "long" "fraglimit" "long" "objective" "string" }
\t"round_end"\t{ "winner" "byte" "reason" "byte" "message" "string" }
\t"round_freeze_end"\t{}
\t"finale_start"\t{ "rushes" "short" }
\t"difficulty_changed"\t{ "newDifficulty" "short" "oldDifficulty" "short" "strDifficulty" "string" }
\t"break_breakable"\t{ "entindex" "long" "userid" "short" "material" "byte" }
\t"break_prop"\t{ "entindex" "long" "userid" "short" }
\t"entity_killed"\t{ "entindex_killed" "long" "entindex_attacker" "long" "entindex_inflictor" "long" "damagebits" "long" }
}
''', force)

    write_if_missing(csgo / "resource" / "ModEvents.res", '''"cstrikeevents"
{
\t"player_footstep"\t{ "userid" "short" }
\t"player_radio"\t{ "userid" "short" "slot" "short" }
\t"player_falldamage"\t{ "userid" "short" "damage" "float" }
\t"player_blind"\t{ "userid" "short" "attacker" "short" "entityid" "short" "blind_duration" "float" }
\t"other_death"\t{ "otherid" "short" "othertype" "string" "attacker" "short" }
\t"item_purchase"\t{ "userid" "short" "team" "short" "loadout" "short" "weapon" "string" }
\t"bomb_beginplant"\t{ "userid" "short" "site" "short" }
\t"bomb_planted"\t{ "userid" "short" "site" "short" }
\t"bomb_defused"\t{ "userid" "short" "site" "short" }
\t"bomb_exploded"\t{ "userid" "short" "site" "short" }
\t"bomb_dropped"\t{ "userid" "short" "entindex" "long" }
\t"bomb_pickup"\t{ "userid" "short" }
\t"bomb_begindefuse"\t{ "userid" "short" "haskit" "bool" }
\t"bomb_abortdefuse"\t{ "userid" "short" }
\t"bomb_beep"\t{ "entindex" "long" }
\t"hostage_follows"\t{ "userid" "short" "hostage" "short" }
\t"hostage_hurt"\t{ "userid" "short" "hostage" "short" }
\t"hostage_killed"\t{ "userid" "short" "hostage" "short" }
\t"hostage_rescued"\t{ "userid" "short" "hostage" "short" "site" "short" }
\t"hostage_rescued_all"\t{}
\t"door_moving"\t{ "entindex" "long" "userid" "short" }
\t"weapon_fire"\t{ "userid" "short" "weapon" "string" "silenced" "bool" }
\t"weapon_fire_on_empty"\t{ "userid" "short" "weapon" "string" }
\t"weapon_reload"\t{ "userid" "short" }
\t"weapon_zoom"\t{ "userid" "short" }
\t"bullet_impact"\t{ "userid" "short" "x" "float" "y" "float" "z" "float" }
\t"hegrenade_detonate"\t{ "userid" "short" "entityid" "short" "x" "float" "y" "float" "z" "float" }
\t"flashbang_detonate"\t{ "userid" "short" "entityid" "short" "x" "float" "y" "float" "z" "float" }
\t"smokegrenade_detonate"\t{ "userid" "short" "entityid" "short" "x" "float" "y" "float" "z" "float" }
\t"molotov_detonate"\t{ "userid" "short" "x" "float" "y" "float" "z" "float" }
\t"decoy_detonate"\t{ "userid" "short" "entityid" "short" "x" "float" "y" "float" "z" "float" }
\t"decoy_firing"\t{ "userid" "short" "entityid" "short" "x" "float" "y" "float" "z" "float" }
\t"grenade_bounce"\t{ "userid" "short" }
\t"nav_blocked"\t{ "area" "long" "blocked" "bool" }
}
''', force)

    bsp_path = csgo / "maps" / "test_arm64.bsp"
    if force or not bsp_path.exists():
        bsp_path.parent.mkdir(parents=True, exist_ok=True)
        bsp_path.write_bytes(build_vbsp_v21_box())

    mdl_dir = csgo / "models"
    mdl_dir.mkdir(parents=True, exist_ok=True)
    mdl_bytes, vvd_bytes, vtx_bytes = build_minimal_error_mdl()
    for fname, raw in [("error.mdl", mdl_bytes), ("error.vvd", vvd_bytes), ("error.dx90.vtx", vtx_bytes)]:
        fpath = mdl_dir / fname
        if force or not fpath.exists():
            fpath.write_bytes(raw)

    weapons = [
        "weapon_deagle", "weapon_revolver", "weapon_elite", "weapon_fiveseven", "weapon_cz75a",
        "weapon_glock", "weapon_p228", "weapon_usp", "weapon_usp_silencer", "weapon_ak47",
        "weapon_aug", "weapon_awp", "weapon_famas", "weapon_g3sg1", "weapon_galil",
        "weapon_galilar", "weapon_m249", "weapon_m3", "weapon_m4a1", "weapon_m4a1_silencer",
        "weapon_mac10", "weapon_mp5navy", "weapon_mp5sd", "weapon_p90", "weapon_scout",
        "weapon_sg550", "weapon_sg552", "weapon_tmp", "weapon_ump45", "weapon_xm1014",
        "weapon_bizon", "weapon_mag7", "weapon_negev", "weapon_sawedoff", "weapon_tec9",
        "weapon_taser", "weapon_hkp2000", "weapon_mp7", "weapon_mp9", "weapon_nova",
        "weapon_p250", "weapon_scar17", "weapon_scar20", "weapon_sg556", "weapon_ssg08",
        "weapon_knifegg", "weapon_knife", "weapon_knife_t", "weapon_hegrenade",
        "weapon_smokegrenade", "weapon_flashbang", "weapon_molotov", "weapon_incgrenade",
        "weapon_decoy", "weapon_tagrenade", "weapon_sensorgrenade", "weapon_c4",
        "weapon_healthshot", "weapon_shield", "weapon_cubemap",
        "weapon_physgun", "weapon_ifm_steadycam",
    ]
    weapon_kv = '''"WeaponData"
{
\t"MaxPlayerSpeed"\t"250"
\t"WeaponType"\t"Pistol"
\t"WeaponPrice"\t"500"
\t"KillAward"\t"300"
\t"CycleTime"\t"0.15"
\t"Damage"\t"30"
\t"clip_size"\t"20"
\t"default_clip"\t"20"
\t"primary_ammo"\t"BULLET_PLAYER_9MM"
\t"viewmodel"\t"models/error.mdl"
\t"playermodel"\t"models/error.mdl"
}
'''
    for wpn in weapons:
        write_if_missing(csgo / "scripts" / f"{wpn}.txt", weapon_kv, force)

    manifest_lines = "\n".join(f'\t"file"\t"scripts/{wpn}.txt"' for wpn in weapons)
    write_if_missing(
        csgo / "scripts" / "weapon_manifest.txt",
        f'"weaponscripts"\n{{\n{manifest_lines}\n}}\n',
        force,
    )

    # RocketUI (RmlUi) clean-room font & RML layout fixtures for headless/minimal client boot
    font_dst = csgo / "rocketui" / "fonts" / "Lato-Black.ttf"
    if force or not font_dst.exists():
        font_dst.parent.mkdir(parents=True, exist_ok=True)
        for sys_font in [
            Path("/System/Library/Fonts/Supplemental/Arial Black.ttf"),
            Path("/System/Library/Fonts/Supplemental/Arial Bold.ttf"),
            Path("/System/Library/Fonts/Supplemental/Arial.ttf"),
        ]:
            if sys_font.exists():
                if font_dst.exists() or font_dst.is_symlink():
                    font_dst.unlink()
                font_dst.symlink_to(sys_font)
                break

    rml_docs = {
        "menu.rml": '<rml><head><title>Menu</title></head><body style="font-family: Lato;"><div>CS:GO Native macOS arm64</div><button id="options-menu-btn">Options</button></body></rml>\n',
        "panel_options.rml": '<rml><head><title>Options</title></head><body style="font-family: Lato;"><button id="save">Save</button><button id="close">Close</button></body></rml>\n',
        "panel_popup.rml": '<rml><head><title>Popup</title></head><body style="font-family: Lato;"><div id="text"></div></body></rml>\n',
        "hud_radar.rml": '<rml><head><title>Radar</title></head><body id="body" style="font-family: Lato;"><div id="container"></div></body></rml>\n',
        "hud_chat.rml": '<rml><head><title>Chat</title></head><body style="font-family: Lato;"><div id="chat_lines"></div><input type="text" id="chat_input"/></body></rml>\n',
        "hud_scoreboard.rml": '<rml><head><title>Scoreboard</title></head><body style="font-family: Lato;"><div id="ct"></div><div id="t"></div></body></rml>\n',
        "hud_buymenu.rml": '<rml><head><title>Buy</title></head><body style="font-family: Lato;"></body></rml>\n',
        "hud_infobar.rml": '<rml><head><title>Info</title></head><body style="font-family: Lato;"></body></rml>\n',
        "hud_killfeed.rml": '<rml><head><title>Killfeed</title></head><body style="font-family: Lato;"></body></rml>\n',
        "hud_loadingscreen.rml": '<rml><head><title>Loading</title></head><body style="font-family: Lato;"></body></rml>\n',
        "hud_pausemenu.rml": '<rml><head><title>Pause</title></head><body style="font-family: Lato;"></body></rml>\n',
        "hud_roundtimer.rml": '<rml><head><title>Timer</title></head><body style="font-family: Lato;"></body></rml>\n',
        "hud_teammenu.rml": '<rml><head><title>Team</title></head><body style="font-family: Lato;"></body></rml>\n',
    }
    for rml_name, rml_body in rml_docs.items():
        write_if_missing(csgo / "rocketui" / rml_name, rml_body, force)

    for scheme in ["SourceScheme.res", "ChatScheme.res", "ClientScheme.res"]:
        write_if_missing(csgo / "resource" / scheme, '"Scheme"\n{\n\t"Colors" {}\n\t"BaseSettings" {}\n\t"Fonts" {}\n\t"Borders" {}\n}\n', force)

    write_if_missing(
        csgo / "resource" / "GameMenu.res",
        '"GameMenu"\n{\n\t"1"\n\t{\n\t\t"label"\t"Quit"\n\t\t"command"\t"Quit"\n\t}\n}\n',
        force,
    )
    (root / "game" / "platform").mkdir(parents=True, exist_ok=True)

    vtf_bytes = build_minimal_vtf()
    for vtf_rel in [
        "materials/console/background01.vtf",
        "materials/console/background01_widescreen.vtf",
        "materials/console/startup_loading.vtf",
        "materials/console/logo.vtf",
        "materials/sprites/radio.vtf",
    ]:
        vp = csgo / vtf_rel
        if force or not vp.exists():
            vp.parent.mkdir(parents=True, exist_ok=True)
            vp.write_bytes(vtf_bytes)

    for vmt_rel in [
        "materials/sprites/radio.vmt",
        "materials/vgui/white.vmt",
        "materials/dev/dev_measuregeneric01.vmt",
    ]:
        write_if_missing(
            csgo / vmt_rel,
            '"UnlitGeneric"\n{\n\t"$basetexture"\t"console/logo"\n}\n',
            force,
        )

    print(f"==> Minimal clean-room CS:GO fixture & VBSP v21 map ready at: {csgo}")


if __name__ == "__main__":
    main()

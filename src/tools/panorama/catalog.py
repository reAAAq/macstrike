"""Index original resources by their Panorama URL and audit the local cache."""
import json
import re
import zlib
from collections import Counter, defaultdict

from panel import publish

# Keep the source in the installed archives. Include native panel dependencies
# and script references even when there is no compatible JS host on the target.
REFERENCE = re.compile(r"file://\{(resources|images)\}/([\w./-]+)")


# A textual inventory for porting the JS host. It does not evaluate code
# or infer dynamically computed properties.
SCRIPT_CALL = re.compile(r"\b([A-Za-z_]\w*API)\s*\.\s*([A-Za-z_]\w*)\s*\(")


def catalog(code, images, output, panels, verify=False):
    resources = {}
    counts = Counter()
    script_apis = defaultdict(lambda: defaultdict(set))
    for name, (length, crc) in code.entries.items():
        entry = dict(size=length, crc32=f"{crc:08x}", archive="panorama/code.pbin")
        counts[name.rsplit(".", 1)[-1]] += 1
        refs = sorted({kind + "/" + path for kind, path in REFERENCE.findall(code.files[name])})
        if refs:
            entry["references"] = refs
        if name.endswith(".js"):
            for api, method in SCRIPT_CALL.findall(code.files[name]):
                script_apis[api][method].add("resources/" + name)
        resources["resources/" + name] = entry

    for key, (crc, preload, archive, offset, length) in images.index.items():
        if verify and key not in images.loose:
            images.read(key)  # includes the preload bytes in the CRC
        chunk = "dir" if archive == 0x7fff else f"{archive:03d}"
        resources["images/" + key] = dict(size=length + len(preload), crc32=f"{crc:08x}",
                                            archive=f"pak01_{chunk}.vpk")
    counts["packed_images"] = len(images.index)
    counts["loose_images"] = len(images.loose)
    paths = {"images/" + k: p for k, p in images.loose.items()}
    fonts = images.game / "panorama/fonts"
    for path in fonts.glob("*.vfont"):
        paths["fonts/" + path.name] = path
        counts["fonts"] += 1
    for name, file in paths.items():
        resources[name] = dict(size=file.stat().st_size, crc32=f"{zlib.crc32(file.read_bytes()):08x}",
                               file=file.relative_to(images.game).as_posix())

    native = {}
    for key, adapter in panels.items():
        options = getattr(adapter, "options", {})
        layout = options.get("layout") or f"layout/hud/{key}.xml"
        native[key] = dict(source=layout, model=options.get("model", "infobar_model"),
                           document=key + ".rml", manifest=key + ".vdf")
    calls = {api: {method: sorted(files) for method, files in methods.items()}
             for api, methods in script_apis.items()}
    index = dict(counts=dict(counts), native=native, resources=resources, script_apis=calls)
    publish(output / "catalog.json", (json.dumps(index, indent=2, sort_keys=True) + "\n").encode())
    print(f"Indexed {len(resources)} installed resources, {len(native)} native panels")

"""Audit Source protocol 4 SendTables from GOTV and POV recordings."""
from pathlib import Path
import struct
import argparse
import json
import subprocess
import tempfile

from google.protobuf import descriptor_pb2, descriptor_pool, message_factory


def sendtable_reader(protoc):
    src = Path(__file__).resolve().parents[1] / "src"
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "schema.bin"
        subprocess.run([str(protoc.resolve()), "-I" + str(src / "common"),
                        "-I" + str(src / "thirdparty/protobuf-2.5.0/src"),
                        "--include_imports", "--descriptor_set_out=" + str(out), str(src / "common/netmessages.proto")], check=True)
        pool = descriptor_pool.DescriptorPool()
        for f in descriptor_pb2.FileDescriptorSet.FromString(out.read_bytes()).file:
            pool.Add(f)
        return message_factory.GetMessageClass(pool.FindMessageTypeByName("CSVCMsg_SendTable"))


def varint(data, pos):
    number = 0
    for shift in range(0, 35, 7):
        if pos >= len(data):
            break
        n = data[pos]
        pos += 1
        if shift == 28 and n > 15:
            raise ValueError("Varint exceeds uint32")
        number |= (n & 127) << shift
        if n < 128:
            return number, pos
    raise ValueError("Missing or invalid varint")


def packet(stream):
    header = stream.read(1072)
    if len(header) != 1072 or header[:12] != b"HL2DEMO\0\x04\0\0\0":
        raise ValueError("Expected Source demo protocol 4")
    while command := stream.read(6):
        if len(command) < 6:
            break
        kind = command[0]
        if kind == 3:
            continue
        if kind in (1, 2):
            stream.seek(160, 1)
        elif kind in (5, 8):
            stream.seek(4, 1)
        elif kind not in (4, 6, 9):
            break
        size_bytes = stream.read(4)
        if len(size_bytes) != 4:
            raise ValueError("Truncated demo command size")
        size, = struct.unpack("<I", size_bytes)
        if kind == 6:
            if size > 16 * 1024 * 1024:
                raise ValueError("Oversized SendTables")
            data = stream.read(size)
            if len(data) != size:
                raise ValueError("Truncated SendTables")
            return data
        stream.seek(size, 1)
    raise ValueError("Missing demo SendTables")


def tables(path, reader):
    with path.open("rb") as stream:
        data = packet(stream)
    pos = 0
    result = {}
    while pos < len(data):
        kind, pos = varint(data, pos)
        length, pos = varint(data, pos)
        if kind != 9 or length > len(data) - pos:
            raise ValueError("Invalid svc_SendTable")
        msg = reader.FromString(data[pos:pos + length])
        pos += length
        if msg.is_end:
            break
        # Both game rules and their proxy can emit identical respawn arrays.
        if not msg.net_table_name or result.get(msg.net_table_name, msg) != msg:
            raise ValueError(f"Conflicting or unnamed send table {msg.net_table_name}")
        result[msg.net_table_name] = msg
    else:
        raise ValueError("Missing end of tables")
    if pos + 2 > len(data):
        raise ValueError("Missing server class count")
    count, = struct.unpack_from("<H", data, pos)
    if not 0 < count <= 512:  # MAX_SERVER_CLASS_BITS = 9 in public/const.h
        raise ValueError("Invalid server class count")
    pos += 2
    classes = {}
    seen = set()
    for _ in range(count):
        if pos + 2 > len(data):
            raise ValueError("Missing server class ID")
        idx, = struct.unpack_from("<H", data, pos)
        pos += 2
        end = data.index(b"\0", pos)
        name = data[pos:end].decode()
        pos = end + 1
        end = data.index(b"\0", pos)
        table = data[pos:end].decode()
        pos = end + 1
        if not name or idx >= count or idx in seen or name in classes or table not in result:
            raise ValueError("Invalid server class")
        seen.add(idx)
        classes[name] = (idx, table)
    if pos != len(data):
        raise ValueError("Unexpected data after server classes")
    return result, classes


def map_props(table):
    # Some arrays have an element descriptor and a length descriptor
    # with the same name. Never lose either during comparison.
    found = {}
    for prop in table.props:
        name = prop.var_name
        if name in found:
            name += "[]" if prop.type == 5 else f"@{prop.type}:{prop.dt_name}"
        if name in found:
            raise ValueError(f"Ambiguous property {table.net_table_name}.{name}")
        found[name] = (prop.type, prop.dt_name, prop.num_bits, prop.num_elements, prop.flags, prop.priority,
                       prop.low_value, prop.high_value)
    return found


def compare(reference, candidate):
    left, lclasses = reference
    right, rclasses = candidate
    missing, extra, changed = [], [], {}
    for table in sorted(left.keys() & right.keys()):
        lhs, rhs = map_props(left[table]), map_props(right[table])
        missing.extend(f"{table}/{key}" for key in sorted(lhs.keys() - rhs.keys()))
        extra.extend(f"{table}/{key}" for key in sorted(rhs.keys() - lhs.keys()))
        for key in sorted(lhs.keys() & rhs.keys()):
            if lhs[key] != rhs[key]:
                changed[f"{table}/{key}"] = (lhs[key], rhs[key])
    return dict(missing_classes=sorted(lclasses.keys() - rclasses.keys()),
                extra_classes=sorted(rclasses.keys() - lclasses.keys()),
                renamed_tables=sorted(k for k in lclasses.keys() & rclasses.keys() if lclasses[k][1] != rclasses[k][1]),
                renumbered_classes=sorted(k for k in lclasses.keys() & rclasses.keys() if lclasses[k][0] != rclasses[k][0]),
                missing_tables=sorted(left.keys() - right.keys()), extra_tables=sorted(right.keys() - left.keys()),
                missing_props=missing, extra_props=extra, changed_props=changed)


def check_regressions(diff, known):
    # Class IDs are build-local. Treat newly missing declarations or
    # *any* changed encoding in a shared table as regressions.
    allowed = {"missing_classes", "missing_tables", "missing_props"}
    if set(known) != allowed or any(not isinstance(known[k], list) for k in allowed):
        raise ValueError("Expected explicit class, table and property lists")
    errors = []
    for key, values in diff.items():
        if key == "renumbered_classes":
            continue
        for value in sorted(set(values) - set(known.get(key, []))):
            errors.append(f"{key}: {value}")
    if errors:
        raise ValueError("SendTable regressions\\n" + "\\n".join(errors))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("local", type=Path)
    parser.add_argument("--protoc", type=Path, required=True)
    parser.add_argument("--json", type=Path)
    parser.add_argument("--known-gaps", type=Path, help="Fail on any difference outside a reviewed JSON list")
    parser.add_argument("--require", action="append", default=[], help="Require a matching Table/field or entire Table")
    args = parser.parse_args()
    reader = sendtable_reader(args.protoc)
    reference, local = tables(args.reference, reader), tables(args.local, reader)
    diff = compare(reference, local)
    for name, (t, c) in (("Reference", reference), ("Local", local)):
        print(f"{name} {len(c)} classes, {len(t)} tables")
    print(", ".join(f"{key} {len(value)}" for key, value in diff.items()))
    if args.json:
        args.json.write_text(json.dumps(diff, indent=2, sort_keys=True) + "\n")
    if args.known_gaps:
        check_regressions(diff, json.loads(args.known_gaps.read_text()))
    for requirement in args.require:
        table, _, prop = requirement.partition("/")
        if table not in local[0] or table not in reference[0]:
            raise SystemExit(f"Missing table {table}")
        left, right = map_props(reference[0][table]), map_props(local[0][table])
        keys = [prop] if prop else sorted(left.keys() | right.keys())
        if any(k not in left or left[k] != right.get(k) for k in keys):
            raise SystemExit(f"Mismatch for {requirement}")


if __name__ == "__main__":
    main()

"""Small protocol-4 cases that don't require an installation or a match."""
from io import BytesIO
from types import SimpleNamespace
import struct
import unittest

import csgo_demo_tables as audit


class Snapshot:
    def __init__(self, data):
        self.data = data

    def open(self, mode):
        return BytesIO(self.data)


class Tables(unittest.TestCase):
    header = b"HL2DEMO\0" + struct.pack("<I", 4) + bytes(1060)
    gaps = dict(missing_classes=[], missing_tables=[], missing_props=[])
    pair = b"\x00\x00Entity\0DT_Test\0"

    @staticmethod
    def reader(buf):
        return SimpleNamespace(is_end=buf == b"!", net_table_name="DT_Test",
                               props=[], payload=buf)

    def parse(self, records, classes, count=1):
        data = records + b"\x09\x01!" + struct.pack("<H", count) + classes
        path = Snapshot(self.header + bytes([6]) + bytes(5) + struct.pack("<I", len(data)) + data)
        return audit.tables(path, SimpleNamespace(FromString=self.reader))

    def test_varint_boundary(self):
        self.assertEqual(audit.varint(b"\xff\xff\xff\xff\x0f", 0), (2**32-1, 5))
        for bad in [b"", b"\x80", b"\xff\xff\xff\xff\x10", b"\x80" * 5]:
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                audit.varint(bad, 0)

    def test_bad_demo_command(self):
        for data in [b"", self.header, self.header + b"\x06",
                     self.header + b"\x06" + bytes(5) + b"\xff" * 4,
                     self.header + b"\x06" + bytes(5) + struct.pack("<I", 100) + b"x"]:
            with self.subTest(size=len(data)), self.assertRaises(ValueError):
                audit.packet(BytesIO(data))

    def test_table_repeats(self):
        _, classes = self.parse(b"\x09\x01a" * 2, self.pair)
        self.assertEqual(classes, {"Entity": (0, "DT_Test")})
        for data in [b"\x09\x01a\x09\x01b", b"\x0a\x01a", b"\x09\x7fa"]:
            with self.subTest(data=data), self.assertRaises(ValueError):
                self.parse(data, self.pair)

    def test_class_list(self):
        for data, count in [(b"", 0), (b"", 513), (b"\0", 1), (self.pair[:-1], 1),
                            (self.pair * 2, 2), (self.pair + b"x", 1),
                            (self.pair.replace(b"Entity", b""), 1),
                            (self.pair.replace(b"DT_Test", b"DT_Missing"), 1)]:
            with self.subTest(data=data, count=count), self.assertRaises(ValueError):
                self.parse(b"\x09\x01a", data, count)

    def test_regressions_are_named(self):
        diff = dict(renumbered_classes=["Entity"], missing_props=["DT_Test/a"])
        accepted = dict(self.gaps, missing_props=["DT_Test/a"])
        audit.check_regressions(diff, accepted)
        audit.check_regressions(dict(diff, missing_props=[]), accepted)
        for key in ["missing_props", "missing_classes", "missing_tables",
                    "extra_tables", "extra_classes", "extra_props", "changed_props", "renamed_tables"]:
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, key):
                audit.check_regressions({key: ["unlisted"]}, accepted)
        with self.assertRaises(ValueError):
            audit.check_regressions(diff, dict(accepted, changed_props=["DT_Test/a"]))


if __name__ == "__main__":
    unittest.main()

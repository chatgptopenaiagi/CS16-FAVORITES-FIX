"""Exercise the published C ABI through the runtime loader of this Python process."""
import argparse
import collections
import ctypes as C
import hashlib
from pathlib import Path
import re
import struct
import unittest

EMPTY = b'"filters" { "favorites" {} "history" {} }'
UINT = C.c_uint
PTR = C.POINTER(UINT)
FIELDS = (b"name", b"address", b"lastplayed", b"appID", b"gamedir", b"accountid")


def record(name=b"First server", endpoint=b"192.0.2.1:27015", extra=b""):
    return (b'"73" { "name" "' + name + b'" "address" "' + endpoint +
            b'" "lastplayed" "00042" "appID" "10" ' + extra + b' }')


def document(favorites=b"", history=b""):
    return b'"filters" {"favorites"{' + favorites + b'}"history"{' + history + b'}}'


def values(data, key):
    return re.findall(rb'"' + key + rb'"\s*"([^"]*)"', data, re.I)


def open_core(path):
    dll = C.CDLL(str(Path(path).resolve()))
    dll.cs16_abi_version.argtypes = []
    dll.cs16_abi_version.restype = UINT
    dll.cs16_merge.argtypes = [C.c_char_p, UINT, C.c_char_p, UINT, C.c_void_p, UINT, PTR, PTR, PTR]
    dll.cs16_merge.restype = C.c_int
    return dll


class MergeTests(unittest.TestCase):
    def invoke(self, data, servers=b"", code=0):
        size, favorites, history = UINT(99), UINT(99), UINT(99)
        counts = [C.byref(v) for v in (size, favorites, history)]
        args = (data, len(data), servers, len(servers))
        self.assertEqual(LIB.cs16_merge(*args, None, 0, *counts), code)
        if code:
            self.assertEqual((size.value, favorites.value, history.value), (0, 0, 0))
            return
        expected = size.value, favorites.value, history.value
        buffer = C.create_string_buffer(size.value + 1)
        buffer[-1] = b"!"
        self.assertEqual(LIB.cs16_merge(*args, buffer, size.value, *counts), 0)
        self.assertEqual(buffer[-1], b"!")
        self.assertEqual((size.value, favorites.value, history.value), expected)
        return buffer.raw[:-1], favorites.value, history.value

    def test_abi_and_process(self):
        self.assertEqual(LIB.cs16_abi_version(), 1)
        self.assertEqual(struct.calcsize("P") * 8, OPTIONS.bits)

    def test_exact_legacy_layout(self):
        expected = b'"filters"\r\n{\r\n\t"favorites"\r\n\t{\r\n\t}\r\n\r\n\t"history"\r\n\t{\r\n\t}\r\n\r\n}\r\n'
        self.assertEqual(self.invoke(EMPTY), (expected, 0, 0))
        self.assertEqual(self.invoke(b'\xef\xbb\xbf"Filters"{"History"{}"Favorites"{}}'), (expected, 0, 0))

    def test_first_metadata_and_history_order(self):
        first = record(extra=b'"gamedir" "cstrike" "ACCOUNTID" ""')
        second = record(b"Second", b"192.000.2.1:027015", b'"accountid" "008"')
        source = document(first + second, second + first + second)
        out, f, h = self.invoke(source, b"192.0.2.1:27015 198.51.100.2:1 198.51.100.2:1")
        self.assertEqual((f, h), (2, 3))
        self.assertEqual(values(out, b"name"), [b"First server", b"198.51.100.2:1", b"Second", b"First server", b"Second"])
        self.assertEqual(values(out, b"accountid"), [b"", b"008", b"", b"008"])
        self.assertEqual(values(out, b"gamedir"), [b"cstrike", b"cstrike"])
        self.assertEqual(values(out, b"lastplayed"), [b"00042", b"0", b"00042", b"00042", b"00042"])
        self.assertEqual(values(out, b"appID"), [b"10", b"0", b"10", b"10", b"10"])
        self.assertEqual(self.invoke(out), (out, f, h))

    def test_name_bytes(self):
        for name in (b"", b"x" * 64, b"a\rb", b"\x01" * 5 + b"Name", b"a\nb", b"a\tb",
                     b"a\x7fb", b"\xff\xfe", "★ 🏆".encode(), b"braces {} spaces \\"):
            with self.subTest(name=name):
                out, f, h = self.invoke(document(record(name), record(name)))
                self.assertEqual((f, h), (1, 1))
                self.assertEqual(values(out, b"name"), [name, name])
                self.assertEqual(self.invoke(out), (out, 1, 1))
                outside = re.sub(rb'"[^"]*"', b"", out)
                self.assertNotRegex(outside, rb' |(?<!\r)\n|\r(?!\n)')
                self.assertFalse(out.startswith(b"\xef\xbb\xbf"))

    def test_reject_unsupported_data_even_in_later_duplicate(self):
        for extra in (b'"unknown" "x"', b'"address" "192.0.2.1:27015"', b'"gameDir" "bad\r"',
                      b'"accountid" "a\x7f"', b'"appID" {}', b'"na\x01me" "x"'):
            with self.subTest(extra=extra):
                self.invoke(document(record() + record(extra=extra)), code=2)
                self.invoke(document(history=record(extra=extra)), code=2)

    def test_invalid_vdf(self):
        for bad in (b"", EMPTY[:-1], EMPTY + b" junk", EMPTY + b"\x00", EMPTY.replace(b"history", b"new"),
                    EMPTY.replace(b"history", b"favorites"), b'"filters"{"favorites"{}}',
                    document(record(b"x" * 65)), document(record(b"a\x00b")), document(record(b'a"b')),
                    document(record(endpoint=b"bad")), document(record().replace(b'"73"', b'"-1"')),
                    document(record().replace(b'"10"', b'"4294967296"')),
                    document(record().replace(b'"00042"', b'"1\x010"')),
                    document(record().replace(b'"name" "First server"', b""))):
            with self.subTest(data=bad[:80]):
                self.invoke(bad, code=2)

    def test_ip_port_syntax(self):
        for bad in (b"256.0.0.0:1", b"1.2.3.4:0", b"1.2.3.4:65536", b"1.2.3.4:", b"1.2.3.4",
                    b"1.2.3.4:+1", b"1.2.3.4:2junk", b"example.org:1", b"[::1]:1",
                    b"1.2.3.4294967296:1", b"\x001.2.3.4:5", b"0" * 70 + b"1.2.3.4:1"):
            with self.subTest(address=bad):
                self.invoke(EMPTY, bad, code=3)
        out, f, h = self.invoke(EMPTY, b" \t0.0.0.0:1\r\n255.255.255.255:65535 000.0.0.0:01 ")
        self.assertEqual((f, h), (2, 0))
        self.assertEqual(values(out, b"address"), [b"0.0.0.0:1", b"255.255.255.255:65535"])

    def test_argument_and_buffer_contract(self):
        size, f, h = UINT(), UINT(), UINT()
        counts = [C.byref(v) for v in (size, f, h)]
        for index in range(3):
            missing = counts.copy()
            missing[index] = None
            self.assertEqual(LIB.cs16_merge(EMPTY, len(EMPTY), None, 0, None, 0, *missing), 1)
        for args in ((None, 0, None, 0, None, 0), (EMPTY, len(EMPTY), None, 1, None, 0),
                     (EMPTY, len(EMPTY), None, 0, None, 1)):
            self.assertEqual(LIB.cs16_merge(*args, *counts), 1)
        expected = self.invoke(EMPTY)[0]
        short = C.create_string_buffer(b"!" * len(expected))
        self.assertEqual(LIB.cs16_merge(EMPTY, len(EMPTY), None, 0, short, len(expected)-1, *counts), 4)
        self.assertEqual(short.raw, b"!" * len(expected) + b"\0")
        self.assertEqual((size.value, f.value, h.value), (len(expected), 0, 0))

    def test_size_limits(self):
        maximum = 4 * 1024 * 1024
        self.assertEqual(self.invoke(EMPTY.ljust(maximum), b" " * (128 * 1024))[1:], (0, 0))
        self.invoke(EMPTY.ljust(maximum + 1), code=5)
        self.invoke(EMPTY, b" " * (128 * 1024 + 1), code=5)
        # Input fits, but canonical indentation and line endings exceed the output limit.
        sample = document(record(extra=b'"gamedir" ""'))
        self.invoke(sample.replace(b'"gamedir" ""', b'"gamedir" "' + b"x" * (maximum - len(sample)) + b'"'), code=5)

    def test_entry_limits(self):
        many = b" ".join(f"192.0.2.1:{port}".encode() for port in range(1, 4097))
        self.assertEqual(self.invoke(EMPTY, many)[1:], (4096, 0))
        self.invoke(EMPTY, many + b" 192.0.2.1:1", code=5)
        self.invoke(document(record()), many, code=5)
        rows = record() * 4096
        self.assertEqual(self.invoke(document(rows, rows))[1:], (1, 4096))
        self.invoke(document(rows + record()), code=5)
        self.invoke(document(history=rows + record()), code=5)

    def test_synthetic_game_cycle_shape(self):
        endpoints = [f"192.0.2.{i}:27015".encode() for i in range(1, 99)]
        favorites = b"".join(record(endpoint=e) for e in endpoints)
        history = b"".join(record(endpoint=e) for e in reversed(endpoints[:6]))
        source = document(favorites, history)
        servers = b"\n".join(endpoints + endpoints[:2])
        out, f, h = self.invoke(source, servers)
        self.assertEqual((f, h), (98, 6))
        for key in FIELDS:
            self.assertEqual(values(source, key), values(out, key))
        self.assertEqual(self.invoke(out, servers), (out, f, h))

    def test_local_historical_fixtures(self):
        if not OPTIONS.private_fixtures:
            self.skipTest("local v1.1 fixture directory was not supplied")
        root = OPTIONS.private_fixtures
        servers = (root / "servers.txt").read_bytes()
        for filename, digest in (
            ("actual-game.vdf", "8794a90536f93ecb4781d5c56d01a06fd4ee27cc768445455c778e032bd9ead0"),
            ("previous-import.vdf", "37507806afa57bc3f0109c6c7b0d856b6a1c1aaaf7c3df642fec885b2e74b5b6"),
        ):
            with self.subTest(filename=filename):
                source = (root / filename).read_bytes()
                self.assertEqual(hashlib.sha256(source).hexdigest(), digest)
                out, f, h = self.invoke(source, servers)
                self.assertEqual((f, h), (98, 6))
                for key in FIELDS:
                    self.assertEqual(values(source, key), values(out, key))
                self.assertEqual(len(set(values(out.split(b'"history"')[0], b"address"))), 98)
                if filename == "actual-game.vdf":
                    self.assertEqual(collections.Counter(values(out, b"appID")), {b"10": 57, b"0": 46, b"730": 1})
                self.assertEqual(self.invoke(out, servers), (out, f, h))
                self.assertEqual(self.invoke(out), (out, f, h))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dll", type=Path)
    parser.add_argument("--bits", type=int, choices=(32, 64), required=True)
    parser.add_argument("--private-fixtures", type=Path)
    OPTIONS = parser.parse_args()
    LIB = open_core(OPTIONS.dll)
    unittest.main(argv=[__file__], verbosity=2)

"""Run a standalone CSFIX executable against disposable installation layouts."""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import unittest

EMPTY = b'"filters" { "favorites" {} "history" {} }'


def row(name=b"First", ip=b"192.0.2.1:27015"):
    return b'"99"{"name" "' + name + b'" "address" "' + ip + b'" "lastplayed" "42" "appID" "10" "gamedir" "cstrike"}'


def doc(favorites=b"", history=b""):
    return b'"Filters"{"favorites"{' + favorites + b'}"history"{' + history + b'}}'


def fixture(root, content=EMPTY, store="config/serverbrowser.vdf"):
    p = root / store
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_bytes(content)
    return p


class InstallerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="csfix-native-")
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name)
        self.game = self.work / "Game 雪 [portable]"
        self.target = fixture(self.game)
        self.args = ["--game-root", self.game]

    def call(self, *args, error=None):
        p = subprocess.run([EXE, *args], capture_output=True, timeout=30, cwd=self.work)
        if error is not None:
            self.assertNotEqual(p.returncode, 0)
            self.assertIn(error, json.loads(p.stderr)["error"])
            return
        self.assertEqual(p.returncode, 0, p.stderr)
        return json.loads(p.stdout)

    def test_cli_contract(self):
        for arg, text in [("--version", b"1.3.0"), ("--help", b"--expect-source")]:
            p = subprocess.run([EXE, arg], capture_output=True, check=True, timeout=10)
            self.assertIn(text, p.stdout)
        for args in [("--apply",), ("--discover", "--apply"), ("--preview", "--wrong"),
                     (*self.args, "--servers"), (*self.args, "--preview", "--apply")]:
            p = subprocess.run([EXE, *args], capture_output=True)
            self.assertEqual(p.returncode, 2, args)

    def test_multiple_roots_and_ambiguous_stores(self):
        second = self.work / "Other installation"
        fixture(second, doc(row()), "platform/config/ServerBrowser.vdf")
        fixture(self.game, doc(row()), "config/rev_ServerBrowser.vdf")
        rows = self.call("--discover", "--scan-root", self.work)
        self.assertEqual(len(rows), 3)
        self.assertTrue(all(r["supported"] for r in rows))
        self.call(*self.args, "--apply", error="Multiple compatible")
        args = [*self.args, "--store", "config/serverbrowser.vdf", "--apply"]
        self.assertEqual(self.call(*args)["favorites"], 0)
        self.assertEqual((self.game / "config/rev_ServerBrowser.vdf").read_bytes(), doc(row()))
        self.assertEqual(self.call("--game-root", second, "--preview")["favorites"], 1)
        self.call(*self.args, "--store", "../other.vdf", "--apply", error="not found")

    def test_steam_external_library_and_shared_only(self):
        steam, library = self.work / "Steam", self.work / "Steam 雪 Library"
        (steam / "steamapps").mkdir(parents=True)
        apps = library / "steamapps"
        apps.mkdir(parents=True)
        path = str(library).replace("\\", "\\\\")
        (steam / "steamapps/libraryfolders.vdf").write_text(
            '"libraryfolders" { "1" { "path" "' + path + '" "apps" { "10" "100" } } }', encoding="utf-8")
        (apps / "appmanifest_10.acf").write_text('"AppState"{"appid" "10" "installdir" "Half-Life"}')
        game = apps / "common/Half-Life"
        file = fixture(game)
        rows = self.call("--discover", "--steam-root", steam)
        self.assertEqual([(r["root"], r["supported"]) for r in rows], [(str(game), True)])
        file.unlink()
        shared = fixture(steam, store="userdata/123/7/remote/serverbrowser_hist.vdf")
        rows = self.call("--discover", "--steam-root", steam)
        self.assertEqual(len(rows), 1)
        self.assertFalse(rows[0]["supported"])
        self.assertIn("Shared Steam", rows[0]["diagnostic"])
        self.assertIn("account-wide serverbrowser_hist.vdf (compatible text schema)", rows[0]["diagnostic"])
        self.call("--game-root", game, "--apply", error="No supported")
        self.assertEqual(shared.read_bytes(), EMPTY)

    def test_missing_and_unknown_data(self):
        self.target.unlink()
        self.call(*self.args, "--apply", error="No supported")
        self.target.write_bytes(doc(row().replace(b'"appID"', b'"future"')))
        self.call(*self.args, "--apply", error="Unsupported VDF")
        self.assertEqual(list(self.target.parent.iterdir()), [self.target])
        self.assertIn(b'"future"', self.target.read_bytes())

    def test_import_metadata_and_history(self):
        original = doc(row(b"A\r\x01") + row(b"Later"), row(b"History") * 2)
        self.target.write_bytes(original)
        imported = self.work / "import.vdf"
        new = row("München ★".encode(), b"198.51.100.1:27016")
        imported.write_bytes(doc(row(b"Conflict") + new + new, row(b"Donor history")))
        args = [*self.args, "--servers", imported]
        pre = self.call(*args, "--preview")
        self.assertEqual([pre[k] for k in ("current","favorites","history","added","existing_duplicates",
                                          "import_duplicates","excluded_import_history")], [2,2,2,1,1,2,1])
        self.assertEqual(self.target.read_bytes(), original)
        changed = self.call(*args, "--apply", "--expect-source", pre["source_sha256"], "--expect-result", pre["result_sha256"])
        data = self.target.read_bytes()
        self.assertEqual(hashlib.sha256(data).hexdigest(), changed["result_sha256"])
        self.assertIn(b'"name"\t"A\r\x01"', data)
        self.assertIn("München ★".encode(), data)
        self.assertEqual(data.count(b'"gamedir"\t"cstrike"'), 4)
        self.assertNotIn(b"Conflict", data)
        self.assertNotIn(b"Donor history", data)
        self.assertEqual(data.count(b'"History"'), 2)
        self.assertFalse(self.call(*args, "--apply")["changed"])
        self.assertEqual(len(list(self.target.parent.glob("*.bak"))), 1)
        path = Path(changed["backup"])
        self.assertEqual(path.read_bytes(), original)
        self.call(*self.args, "--restore", path)
        self.assertEqual(self.target.read_bytes(), data)
        restored = self.call(*self.args, "--restore", path, "--apply")
        self.assertEqual(self.target.read_bytes(), original)
        self.assertEqual(Path(restored["backup"]).read_bytes(), data)

    def test_txt_validation_and_stale_preview(self):
        path = self.work / "servers.txt"
        path.write_bytes(b"\xef\xbb\xbf192.0.2.1:27015\n192.000.2.1:027015")
        args = [*self.args, "--servers", path]
        pre = self.call(*args, "--preview")
        self.assertEqual((pre["added"], pre["import_duplicates"]), (1, 1))
        path.write_bytes(b"198.51.100.1:27016")
        self.call(*args, "--expect-result", pre["result_sha256"], "--apply", error="digest mismatch")
        self.call(*args, "--expect-source", "0"*64, "--apply", error="digest mismatch")
        path.write_bytes(b"999.0.0.1:0")
        self.call(*args, "--apply", error="Invalid IPv4")
        self.assertEqual(self.target.read_bytes(), EMPTY)

    def test_tampered_and_foreign_backups(self):
        path = Path(self.call(*self.args, "--apply")["backup"])
        copy = self.work / path.name
        shutil.copyfile(path, copy)
        self.call(*self.args, "--restore", copy, "--apply", error="belonging")
        path.write_bytes(b"changed")
        self.call(*self.args, "--restore", path, "--apply", error="SHA-256 mismatch")

    def test_running_process(self):
        exe = self.game / "hl.exe"
        shutil.copyfile(Path(os.environ["SystemRoot"]) / "System32/sort.exe", exe)
        with subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL) as process:
            try:
                self.call(*self.args, "--apply", error="Close the game")
            finally:
                process.communicate(b"", timeout=10)
        self.assertEqual(self.target.read_bytes(), EMPTY)

    def test_readonly_and_busy(self):
        self.target.chmod(stat.S_IREAD)
        try:
            self.call(*self.args, "--apply", error="read-only")
        finally:
            self.target.chmod(stat.S_IWRITE)
        lock = Path(str(self.target) + ".csfix.lock")
        lock.write_bytes(b"another writer")
        self.call(*self.args, "--apply", error="lock")
        self.assertEqual(lock.read_bytes(), b"another writer")
        self.assertEqual(self.target.read_bytes(), EMPTY)

    def test_directory_denies_new_files(self):
        import csv
        sid = next(csv.reader([subprocess.check_output(["whoami","/user","/fo","csv","/nh"],text=True).strip()]))[1]
        folder = self.target.parent
        subprocess.run(["icacls",folder,"/deny","*"+sid+":(WD)"],capture_output=True,check=True)
        try:
            self.call(*self.args, "--apply", error="unwritable")
            self.assertEqual(self.target.read_bytes(), EMPTY)
        finally:
            subprocess.run(["icacls",folder,"/remove:d","*"+sid],capture_output=True,check=True)

    def test_failed_replace_and_retry(self):
        # Deny delete-sharing only. Validation, backup and staging can proceed.
        from ctypes import wintypes as W
        create = C.windll.kernel32.CreateFileW
        create.argtypes = [W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
        create.restype = W.HANDLE
        handle = create(str(self.target),0x80000000,1,None,3,0,None)
        self.assertNotEqual(handle,C.c_void_p(-1).value)
        try:
            self.call(*self.args, "--apply", error="Verified backup")
        finally:
            C.windll.kernel32.CloseHandle(W.HANDLE(handle))
        self.assertEqual(self.target.read_bytes(), EMPTY)
        backups = list(self.target.parent.glob("*.bak"))
        self.assertEqual(len(backups), 1)
        self.assertEqual(backups[0].read_bytes(), EMPTY)
        self.assertFalse(list(self.target.parent.glob("*.tmp")))
        self.assertTrue(self.call(*self.args, "--apply")["changed"])

    def test_interruption_after_verified_staging(self):
        if not PROBE:
            self.skipTest("build-tree crash probe not supplied")
        (self.game / ".csfix-crash-test").touch()
        proc = subprocess.run([PROBE, self.game], capture_output=True, timeout=30)
        self.assertEqual(proc.returncode, 86, proc.stderr)
        self.assertEqual(self.target.read_bytes(), EMPTY)
        backups = list(self.target.parent.glob("*.bak"))
        self.assertEqual(len(backups), 1)
        self.assertEqual(backups[0].read_bytes(), EMPTY)
        self.assertFalse(Path(str(self.target) + ".csfix.lock").exists())
        orphan, = self.target.parent.glob("*.tmp")
        self.assertTrue(self.call(*self.args, "--apply")["changed"])
        self.assertEqual(self.target.read_bytes(), orphan.read_bytes())
        self.call(*self.args, "--restore", backups[0], "--apply")
        self.assertEqual(self.target.read_bytes(), EMPTY)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("exe",type=Path)
    p.add_argument("--crash-probe",type=Path)
    options = p.parse_args()
    EXE = options.exe.resolve()
    PROBE = options.crash_probe.resolve() if options.crash_probe else None
    unittest.main(argv=[__file__],verbosity=2)

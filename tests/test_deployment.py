"""Exercise installed PowerShell tools in disposable directories on Windows."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

EMPTY = b'"filters" { "favorites" {} "history" {} }'
ZERO = "0" * 64


def digest(data):
    return hashlib.sha256(data).hexdigest().upper()


def run_tool(script, args, temp, expect=None):
    # Pass arbitrary literal paths as process arguments. No path is embedded in code.
    command = "$ErrorActionPreference='Stop'; & $env:CSFIX_SCRIPT @params | ConvertTo-Json -Compress"
    command = "$params = Get-Content -Raw -LiteralPath $env:CSFIX_PARAMS | ConvertFrom-Json -AsHashtable; " + command
    arg_file = temp / "arguments.json"
    arg_file.write_text(json.dumps(args), encoding="utf-8")
    env = dict(os.environ, CSFIX_SCRIPT=str(script), CSFIX_PARAMS=str(arg_file), TEMP=str(temp), TMP=str(temp))
    result = subprocess.run(["pwsh", "-NoProfile", "-NonInteractive", "-Command", command],
                            env=env, text=True, capture_output=True, timeout=60, encoding="utf-8", errors="replace")
    if expect is not None:
        if result.returncode == 0 or expect not in result.stderr:
            raise AssertionError(f"Expected failure containing {expect!r}: {result.stderr}")
        return
    if result.returncode:
        raise AssertionError(result.stderr)
    return json.loads(result.stdout)


class DeploymentTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.staging = tempfile.TemporaryDirectory(prefix="csfix-tools-")
        cls.addClassCleanup(cls.staging.cleanup)
        cls.stage = Path(cls.staging.name)
        cls.tools = cls.stage / "CSFIX tools [external]"
        run_tool(OPTIONS.package / "Install-CS16Favorites.ps1", {"Destination": str(cls.tools)}, cls.stage)
        cls.merge = cls.tools / "Import-CS16Favorites.ps1"
        cls.restore = cls.tools / "Restore-CS16Favorites.ps1"

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="csfix-test-")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.game = self.root / "Game copy [1]"
        self.target = self.game / "config" / "serverbrowser.vdf"
        self.target.parent.mkdir(parents=True)
        self.target.write_bytes(EMPTY)
        self.args = {"GameRoot": str(self.game)}

    def test_preview_apply_noop_restore(self):
        path = self.root / "input list.txt"
        path.write_bytes(b"192.0.2.10:27015\n192.0.2.10:27015")
        args = dict(self.args, ServerList=str(path))
        pre = run_tool(self.merge, args, self.root)
        self.assertEqual(pre["Mode"], "Preview")
        self.assertEqual((pre["Favorites"], pre["History"]), (1, 0))
        self.assertEqual(self.target.read_bytes(), EMPTY)
        self.assertIsNone(pre["Backup"])
        preview = Path(pre["Output"])
        self.assertFalse(preview.is_relative_to(self.game))
        self.assertEqual(digest(preview.read_bytes()), pre["SHA256"])
        applied = run_tool(self.merge, dict(args, Apply=True, ExpectedSourceSHA256=pre["SourceSHA256"],
                                           ExpectedOutputSHA256=pre["SHA256"]), self.root)
        backup = Path(applied["Backup"])
        self.assertEqual(backup.read_bytes(), EMPTY)
        self.assertEqual(digest(EMPTY), applied["BackupSHA256"])
        self.assertEqual(self.target.read_bytes(), preview.read_bytes())
        again = run_tool(self.merge, dict(args, Apply=True), self.root)
        self.assertIsNone(again["Backup"])
        restore_args = dict(self.args, Backup=str(backup), BackupSHA256=applied["BackupSHA256"])
        check = run_tool(self.restore, restore_args, self.root)
        self.assertEqual(check["Mode"], "Restore preview")
        self.assertEqual(self.target.read_bytes(), preview.read_bytes())
        undone = run_tool(self.restore, dict(restore_args, Apply=True), self.root)
        self.assertEqual(self.target.read_bytes(), EMPTY)
        self.assertEqual(Path(undone["Backup"]).read_bytes(), preview.read_bytes())
        self.assertEqual(undone["BackupSHA256"], pre["SHA256"])

    def test_invalid_inputs_and_changed_preview(self):
        run_tool(self.merge, dict(self.args, ExpectedSourceSHA256=ZERO, Apply=True), self.root, "Source digest")
        run_tool(self.merge, dict(self.args, ExpectedOutputSHA256=ZERO, Apply=True), self.root, "Output digest")
        self.target.write_bytes(b'"future"{}')
        run_tool(self.merge, dict(self.args, Apply=True), self.root, "code 2")
        self.assertEqual(self.target.read_bytes(), b'"future"{}')
        self.assertEqual(list(self.target.parent.iterdir()), [self.target])

    def test_backup_identity(self):
        applied = run_tool(self.merge, dict(self.args, Apply=True), self.root)
        backup = Path(applied["Backup"])
        args = dict(self.args, Backup=str(backup), BackupSHA256=ZERO, Apply=True)
        run_tool(self.restore, args, self.root, "Backup digest mismatch")
        elsewhere = self.root / backup.name
        shutil.copyfile(backup, elsewhere)
        run_tool(self.restore, dict(args, Backup=str(elsewhere), BackupSHA256=digest(EMPTY)), self.root,
                 "beside the target")
        self.assertEqual(digest(self.target.read_bytes()), applied["SHA256"])

    def test_busy_writer(self):
        lock = self.target.with_name(self.target.name + ".csfix.lock")
        lock.write_bytes(b"owned by another writer")
        run_tool(self.merge, dict(self.args, Apply=True), self.root, "csfix.lock")
        self.assertEqual(lock.read_bytes(), b"owned by another writer")
        self.assertEqual(self.target.read_bytes(), EMPTY)

    def test_running_game_guard(self):
        # A temporary OS line-sorter waits on stdin under the synthetic game's
        # process name. Closing stdin ends it without touching any game process.
        fake = self.game / "hl.exe"
        shutil.copyfile(Path(os.environ["SystemRoot"]) / "System32" / "sort.exe", fake)
        with subprocess.Popen([str(fake)], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL) as proc:
            try:
                run_tool(self.merge, dict(self.args, Apply=True), self.root, "Close Counter-Strike")
                self.assertEqual(self.target.read_bytes(), EMPTY)
            finally:
                proc.communicate(input=b"", timeout=10)

    def test_external_install_and_integrity(self):
        install = OPTIONS.package / "Install-CS16Favorites.ps1"
        run_tool(install, {"Destination": str(self.tools)}, self.root, "new external tools directory")
        run_tool(install, {"Destination": str(self.game / "tools")}, self.root, "outside the game")
        bad = self.root / "modified"
        shutil.copytree(self.tools, bad)
        # Alter a copy of the text header. Verification must stop before native loading.
        (bad / "src" / "favorites.h").write_bytes(b"changed")
        run_tool(bad / "Import-CS16Favorites.ps1", self.args, self.root, "Integrity check failed")
        self.assertEqual(self.target.read_bytes(), EMPTY)

    def test_private_copy_end_to_end(self):
        if not OPTIONS.private_fixtures:
            self.skipTest("local v1.1 fixture directory was not supplied")
        original = (OPTIONS.private_fixtures / "actual-game.vdf").read_bytes()
        self.target.write_bytes(original)
        servers = self.root / "input.txt"
        servers.write_bytes((OPTIONS.private_fixtures / "servers.txt").read_bytes() + b"\n192.0.2.240:54321")
        applied = run_tool(self.merge, dict(self.args, ServerList=str(servers), Apply=True), self.root)
        self.assertEqual((applied["Favorites"], applied["History"]), (99, 6))
        self.assertEqual(Path(applied["Backup"]).read_bytes(), original)
        run_tool(self.restore, dict(self.args, Apply=True, Backup=applied["Backup"],
                                    BackupSHA256=applied["BackupSHA256"]), self.root)
        self.assertEqual(self.target.read_bytes(), original)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("--private-fixtures", type=Path)
    OPTIONS = parser.parse_args()
    OPTIONS.package = OPTIONS.package.resolve()
    unittest.main(argv=[__file__], verbosity=2)

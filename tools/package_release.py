"""Package verified native binaries with their Git revision and engineering receipt."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
EXES = ("CSFIX-SETUP.exe", "CSFIX-SETUP-x86.exe")


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def verify(path):
    with zipfile.ZipFile(path) as archive:
        entries = archive.namelist()
        if len(set(entries)) != len(entries) or archive.testzip():
            raise ValueError("Invalid archive or duplicate names")
        sums = {}
        for line in archive.read("SHA256SUMS").decode().splitlines():
            digest, name = line.split("  ", 1)
            if name in sums:
                raise ValueError("Duplicate manifest entry")
            sums[name] = digest
        if set(entries) != set(sums) | {"SHA256SUMS"} or "SHA256SUMS" in sums:
            raise ValueError("Archive inventory mismatch")
        for name, digest in sums.items():
            if sha(archive.read(name)) != digest:
                raise ValueError(f"Hash mismatch for {name}")
        return len(sums)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", type=Path)
    parser.add_argument("--package", type=Path)
    parser.add_argument("--receipt", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.verify:
        print(f"Verified {verify(args.verify)} payload hashes")
        return
    if not all((args.package, args.receipt, args.output)):
        parser.error("supply --package, --receipt and --output, or use --verify ZIP")
    if args.output.exists():
        parser.error("choose a new output file")
    receipt = json.loads(args.receipt.read_text(encoding="utf-8-sig"))
    head = git("rev-parse","HEAD").decode().strip()
    if receipt["commit"] != head:
        parser.error("receipt commit does not match HEAD")
    payload = {name:(args.package/name).read_bytes() for name in EXES}
    for name in EXES:
        if sha(payload[name]) != receipt["executables"][name]["sha256"]:
            parser.error(f"receipt hash mismatch for {name}")
    with zipfile.ZipFile(io.BytesIO(git("archive","--format=zip",head))) as source:
        for name in source.namelist():
            if not name.endswith("/"):
                payload["project/"+name] = source.read(name)
    payload["ENGINEERING-RECEIPT.json"] = args.receipt.read_bytes()
    payload["README.txt"] = (
        "CS16 Favorites Fix 1.3.0\r\n\r\nOpen CSFIX-SETUP.exe on x64 Windows, or CSFIX-SETUP-x86.exe on x86.\r\n"
        "Select a compatible store and preview before applying. Close the target game before writing.\r\n"
        "User guide: project/docs/INSTALLER.md. Recovery: project/docs/GUI.md and project/docs/CLI.md.\r\n"
        "Developer SDK: project/bin and project/src/favorites.h. Checksums: SHA256SUMS.\r\n"
    ).encode()
    payload["SHA256SUMS"] = "".join(f"{sha(payload[n])}  {n}\n" for n in sorted(payload)).encode()
    output = args.output.resolve()
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as file:
        temporary = Path(file.name)
    try:
        with zipfile.ZipFile(temporary, "w") as archive:
            for name in sorted(payload):
                entry = zipfile.ZipInfo(name, (2026,12,10,0,0,0))
                archive.writestr(entry,payload[name],compress_type=zipfile.ZIP_DEFLATED,compresslevel=9)
        count = verify(temporary)
        # On Windows rename fails if another process published the destination.
        os.rename(temporary,output)
        print(f"{output}\n{count} verified payloads\nSHA-256 {sha(output.read_bytes())}")
    finally:
        temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    main()

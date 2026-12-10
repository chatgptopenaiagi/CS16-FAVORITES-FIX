"""Check the tracked engineering files against SOURCE-SHA256SUMS."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = "SOURCE-SHA256SUMS"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="refresh after staging intended file additions/removals")
    args = parser.parse_args()
    tracked = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).decode("utf-8").split("\0")
    paths = sorted(p for p in tracked if p and p != MANIFEST and not p.startswith("bin/"))
    if "src/favorites.cpp" not in paths:
        parser.error("run in a checkout with the project sources in the index")
    lines = [f"{hashlib.sha256((ROOT / p).read_bytes()).hexdigest()}  {p}\n" for p in paths]
    checked = "".join(lines).encode()
    file = ROOT / MANIFEST
    if args.write:
        file.write_bytes(checked)
    elif file.read_bytes() != checked:
        sys.exit("SOURCE-SHA256SUMS mismatch")
    print(f"Verified {len(paths)} engineering file digests" if not args.write else f"Wrote {len(paths)} entries")


if __name__ == "__main__":
    main()

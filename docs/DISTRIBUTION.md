# Release contents and verification

The private v1.3.0 release contains the Windows ZIP, standalone executables and a checksum list. The ZIP can be unpacked in a user-writable external folder.

| ZIP member | Purpose |
| --- | --- |
| `CSFIX-SETUP.exe` | Native x64 GUI and CLI |
| `CSFIX-SETUP-x86.exe` | Native x86 GUI and CLI |
| `README.txt` | Entry points after extraction |
| `project/bin/`, `project/src/favorites.h` | Original verified developer DLLs, matching import libraries and public ABI header |
| `project/` | Source tree exported from the exact release commit, including build scripts, test sources, documentation and the synthetic example list |
| `ENGINEERING-RECEIPT.json` | Release commit, executable digests, test results and limits |
| `SHA256SUMS` | SHA-256 of every other ZIP member |

Compare the ZIP digest with the release checksum list. To verify every member without extracting, run `python project/tools/package_release.py --verify <zip-path>` from the extracted directory. The inner `project/SHA256SUMS` belongs to the legacy PowerShell package. The outer manifest covers the complete distribution. These hashes depend on obtaining the expected release metadata from a trusted source. The executables are unsigned.

## Rebuild and package

Run `Build-Windows.ps1` in a clean checkout. It writes the two installers and `INSTALLER-SHA256SUMS` in `out/package`. Run the tests documented in [Testing](TESTING.md). To package, supply a JSON engineering receipt with the exact Git HEAD in `commit` and an `executables` object keyed by both EXE names, each containing its observed `sha256`. Record the actual test evidence alongside those required fields.

```powershell
python tools/package_release.py --package out/package --receipt receipt.json --output CSFIX-1.3.0-Windows.zip
python tools/package_release.py --verify CSFIX-1.3.0-Windows.zip
```

The packager exports tracked files from the commit, checks the input EXEs against the receipt and verifies the finished archive before publishing it under a new filename. Working directories, game files, personal logs and private fixtures are excluded.

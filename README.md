# CS16 Favorites Fix

CSFIX manages Counter-Strike 1.6 favorites from an external Windows application. Select a game folder and compatible store, preview a TXT or VDF import, and apply it with a verified backup. Repair removes duplicate favorites while retaining first-occurrence metadata and the destination history.

**Installer 1.3.0 · Storage ABI 1 · Windows x64 and x86.** Extract the release ZIP and open `CSFIX-SETUP.exe`, or `CSFIX-SETUP-x86.exe` for a 32-bit process. Each EXE contains the storage core and its C++ runtime. The original verified developer DLLs and PowerShell utilities are also included. [Download v1.3.0](https://github.com/chatgptopenaiagi/CS16-FAVORITES-FIX/releases/tag/v1.3.0)

![Native installer preview with two synthetic game installations](docs/images/favorites-installer.png)

**Discover** checks conventional local folders and Steam library metadata. **Browse folder** selects a custom installation. Each candidate is validated before use. Account-wide Steam stores and unsupported VDF structures are read-only. [GUI guide](docs/GUI.md) · [Storage discovery](docs/DIRECTORY-DISCOVERY.md) · [CLI reference](docs/CLI.md) · [Package verification](docs/DISTRIBUTION.md)

## Existing PowerShell workflow

Use PowerShell 7.4 or newer. Point `-GameRoot` at an isolated copy containing `config\serverbrowser.vdf`. Supply your own whitespace-separated list of `IPv4:port` values. Omitting `-ServerList` normalizes the current file and deduplicates favorites.

```powershell
$game = 'D:\Test copies\Counter-Strike'
$list = 'D:\Imports\servers.txt'
$preview = .\Import-CS16Favorites.ps1 -GameRoot $game -ServerList $list
$preview | Format-List Favorites, History, Output, SHA256, SourceSHA256
```

The preview is a separate file in the user's temporary directory. Apply accepts both hashes to bind the write to the input and result you reviewed. The returned backup path and digest are sufficient to restore the previous bytes. [Installation and restoration](docs/INSTALLATION.md)

## Engineering evidence

CSFIX-002 built both native EXEs and passed the ABI and GUI tests on each architecture. Each EXE passed 12 installer tests, including cross-library discovery, interruption after verified staging, denied writes, idempotence and exact restoration. Disposable targets on two physical disks passed discovery, apply and restore. [Full test scope](docs/TESTING.md)

| Check | CSFIX-001 result |
| --- | --- |
| Original v1.1 binaries | Original 74 counted checks passed separately under 32-bit and 64-bit Windows Python |
| Reviewed build | MSVC Release DLL and linked C++ caller passed for each architecture |
| Core regressions | 12 test methods per architecture, including the private historical fixtures |
| Historical game capture | 98 unique favorites and six history records survived the merge |
| File operations | Isolated preview, apply, backup, repeat apply and byte-exact restore tested |
| Rebuild fidelity | Two clean output directories produced identical SHA-256 values for both DLLs and both import libraries |

[Testing and evidence](docs/TESTING.md) · [Compatibility](docs/COMPATIBILITY.md)

## Repository guide

| Task | Reference |
| --- | --- |
| Install externally, preview, apply, restore | [Native installer](docs/INSTALLER.md) · [PowerShell](docs/INSTALLATION.md) |
| Rebuild or verify a package | [Build](docs/BUILD.md) · [Runtime hashes](SHA256SUMS) · [Source hashes](SOURCE-SHA256SUMS) |
| Call the core from another program | [Architecture and ABI](docs/ARCHITECTURE.md) · [Public header](src/favorites.h) |
| Understand accepted bytes and limits | [VDF format](docs/VDF-FORMAT.md) |
| Trace the defect and earlier observations | [Research](docs/RESEARCH.md) |
| Investigate a rejection or failed restore | [Troubleshooting](docs/TROUBLESHOOTING.md) |
| Review changes or contribute | [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [Engineering constraints](AGENTS.md) |
| Report a security issue or review future work | [Security](SECURITY.md) · [Roadmap](docs/ROADMAP.md) |

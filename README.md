# CS16 Favorites Fix

CSFIX merges IPv4 server addresses into the Counter-Strike 1.6 favorites file at `config\serverbrowser.vdf`. The C++17 core reads the current favorites and history, keeps the metadata of the first favorite for each endpoint, and emits the tabs and CRLF expected by the legacy browser. PowerShell handles file access, preview, backup and restoration from outside the game.

**Core 1.2.0 · C ABI 1 · Windows x86 and x64.** This project covers VDF storage. The game continues to use its own browser and matchmaking libraries.

## Preview a merge

Use PowerShell 7.4 or newer. Point `-GameRoot` at an isolated copy containing `config\serverbrowser.vdf`. Supply your own whitespace-separated list of `IPv4:port` values. Omitting `-ServerList` normalizes the current file and deduplicates favorites.

```powershell
$game = 'D:\Test copies\Counter-Strike'
$list = 'D:\Imports\servers.txt'
$preview = .\Import-CS16Favorites.ps1 -GameRoot $game -ServerList $list
$preview | Format-List Favorites, History, Output, SHA256, SourceSHA256
```

The preview is a separate file in the user's temporary directory. Apply accepts both hashes to bind the write to the input and result you reviewed. The returned backup path and digest are sufficient to restore the previous bytes. [Installation and restoration](docs/INSTALLATION.md)

## Engineering evidence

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
| Install externally, preview, apply, restore | [Installation](docs/INSTALLATION.md) |
| Rebuild or verify a package | [Build](docs/BUILD.md) · [Runtime hashes](SHA256SUMS) · [Source hashes](SOURCE-SHA256SUMS) |
| Call the core from another program | [Architecture and ABI](docs/ARCHITECTURE.md) · [Public header](src/favorites.h) |
| Understand accepted bytes and limits | [VDF format](docs/VDF-FORMAT.md) |
| Trace the defect and earlier observations | [Research](docs/RESEARCH.md) |
| Investigate a rejection or failed restore | [Troubleshooting](docs/TROUBLESHOOTING.md) |
| Review changes or contribute | [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [Engineering constraints](AGENTS.md) |
| Report a security issue or review future work | [Security](SECURITY.md) · [Roadmap](docs/ROADMAP.md) |

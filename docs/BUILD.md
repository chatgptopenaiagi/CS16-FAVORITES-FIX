# Build and verify

Version 1.3.0 also builds `out/package/CSFIX-SETUP.exe` and `out/package/CSFIX-SETUP-x86.exe`, with their own `INSTALLER-SHA256SUMS`. The Windows SDK resource compiler embeds an icon and version metadata. Both EXEs link the storage archive and MSVC runtime statically. CTest runs the native GUI integration test and ABI caller. Test-only GUI and crash-probe binaries remain in the build tree. Release packaging uses the retained v1.2.0 developer binaries in `project/bin`. [Distribution procedure](DISTRIBUTION.md)

For a Windows Release build, use Visual Studio 2022 or 2026 with the x86/x64 C++ tools, a Windows SDK, CMake with the matching Visual Studio generator, and PowerShell 7.4+. The script discovers Visual Studio through `vswhere` and pins the CMake generator instance. It looks for the bundled CMake first, then an executable on `PATH`.

```powershell
pwsh -NoProfile -File .\Build-Windows.ps1
```

The script configures `out/build-Win32` and `out/build-x64`, compiles each DLL and import library, runs a linked C++ caller with CTest and assembles `out/package`. The package includes a fresh `SHA256SUMS`. The DLL links the MSVC runtime statically. `-OutputRoot` selects another build directory and `-VisualStudioPath` selects a discovered VS instance. Use a fresh output directory when changing compiler instances.

## Reproduce the release comparison

```powershell
.\Build-Windows.ps1 -OutputRoot .\out\first
.\Build-Windows.ps1 -OutputRoot .\out\second
$first = Get-Content -LiteralPath .\out\first\package\SHA256SUMS
$second = Get-Content -LiteralPath .\out\second\package\SHA256SUMS
if (Compare-Object $first $second) { throw 'Package digests differ' }
if (Compare-Object (Get-Content .\out\first\package\INSTALLER-SHA256SUMS) (Get-Content .\out\second\package\INSTALLER-SHA256SUMS)) { throw 'Installer digests differ' }
```

The CSFIX-001 clean-build comparison used the same sources, SDK, compiler and Release configuration in two output trees. MSVC compilation and linking use `/Brepro`. Different compiler or SDK versions can produce other hashes. The committed binaries' digests are recorded in [the runtime manifest](../SHA256SUMS).

## Verify a checkout

```powershell
. .\CS16-Files.ps1
Test-CS16Package $PWD.Path
python tools/source_manifest.py
```

The package verifier checks the fixed inventory and SHA-256 values of its nine payload files. The source verifier covers tracked engineering files, including the runtime manifest. Git checkout line endings are pinned in `.gitattributes`. To update after review, stage intended file additions/removals, run `python tools/source_manifest.py --write`, stage `SOURCE-SHA256SUMS` and run the verifier again. Building writes a new runtime manifest under the output root. A maintainer can promote the reviewed `bin` files and matching manifest together.

## CSFIX-001 workstation

| Capability | Observed |
| --- | --- |
| Windows | x64, build 10.0.29716 |
| Visual Studio | VS 2026 Build Tools and Community discovered. Release used Build Tools 18.12 and MSVC 19.52.37029.0 |
| SDK and generator | Windows SDK 10.0.26100.0, Visual Studio 18 2026, Win32 and x64 platforms |
| CMake and Ninja | Bundled CMake 4.3.1-msvc1 and Ninja 1.13.2. The release used the Visual Studio generator |
| Python | 3.15.2 x64 and 3.14.0a7 x86 ran tests. The launcher also listed Python 3.10 |
| Shells | PowerShell 7.7.1 and Windows PowerShell 5.1.29716.1001 |
| Git and GitHub CLI | Git 2.56.1.windows.1 and gh 2.106.1 |

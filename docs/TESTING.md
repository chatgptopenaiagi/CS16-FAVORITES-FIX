# Testing and evidence

Run from the checkout in PowerShell. Use Python interpreters whose process architectures match the DLLs. The launcher selectors below match the CSFIX-001 workstation. On another machine use the equivalent architecture-specific Python executables.

```powershell
.\Build-Windows.ps1
py -3.15 -B tests/test_core.py out/package/bin/CS16FavoritesCore-x64.dll --bits 64
py -3.14-32 -B tests/test_core.py out/package/bin/CS16FavoritesCore-x86.dll --bits 32
py -3.15 -B tests/test_deployment.py out/package
python tools/source_manifest.py
```

The native build runs the C++ caller via CTest. The Python suite loads the actual DLL with `ctypes`, verifies process bitness and calls both exports. Deployment tests run the installed scripts as new PowerShell processes. They exercise literal paths with spaces and brackets, same-target writer exclusion and a simulated running game in a disposable directory.

## Private evidence

Maintainers with the unmodified v1.1 fixtures can append `--private-fixtures '<v1.1 tests directory>'` to either Python suite. That directory must contain `actual-game.vdf`, `previous-import.vdf` and `servers.txt`. Core tests check the expected VDF digests and compare property bytes in order. Deployment tests restore a copied capture to its original bytes. The default checkout uses generated data and reports the missing private-fixture test in each suite as skipped.

## Observed local results, 2026-12-10

| Artifact and environment | Result |
| --- | --- |
| Supplied v1.1 x86 DLL, original Python suite and fixtures | **Passed**, 74 counted checks in 32-bit Python |
| Supplied v1.1 x64 DLL, same suite and fixtures | **Passed**, 74 counted checks in 64-bit Python |
| Reviewed x86 Release, native caller and reviewed Python suite | **Passed**, 1/1 CTest and 12/12 Python methods |
| Reviewed x64 Release, native caller and reviewed Python suite | **Passed**, 1/1 CTest and 12/12 Python methods |
| Windows file utilities, x64 PowerShell, private fixtures supplied | **Passed**, 7/7 Python integration methods |
| Two clean output trees, same toolchain | **Passed**, both DLLs and both import libraries matched by SHA-256 |
| Live game launch, server connection, second live installation | **Untested in this mission** |

The original suite counts assertions using its own counter. The reviewed suite reports test methods, many with multiple cases and checks. The two counts measure different things. The v1.1 suite expects optional fields to disappear. The reviewed suite requires these fields to survive.

On the exact game capture, the core retained 98 favorites and six history records. The tests compared all 104 name, address, timestamp and app ID values and verified repeat-merge stability. The older v1.1 import fixture retained its `gamedir` and `accountid` values. In a separate end-to-end file test, adding a new synthetic endpoint to a copied capture produced 99 favorites and six history records. Verified restore recovered the original capture bytes.

## Hosted checks

The workflow uses a Windows runner, builds both target architectures, tests native callers, verifies the checked-in digests and runs matching Python processes against the rebuilt and checked-in DLLs. It tests the external file utilities against a rebuilt package. The private-fixture tests report skips on hosted runners. Use the run attached to a commit for its hosted status. [Windows workflow](../.github/workflows/windows.yml) · [Hosted runner reference](https://docs.github.com/en/actions/reference/runners/github-hosted-runners) · [Python architecture selection](https://github.com/actions/setup-python)

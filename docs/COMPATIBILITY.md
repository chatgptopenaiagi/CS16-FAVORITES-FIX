# Compatibility

## Standalone installer 1.3.0

Windows x64 and WOW64 x86 executables ran on the test workstation. App 10 discovery was verified with synthetic Steam manifests and a second library. Standalone and portable game-shaped folders were exercised on local NTFS. The two example live installations were inspected read-only. A compatible alternate store can coexist with the primary store. Live game consumption, Steam Cloud, a native 32-bit OS, ARM64 and remote filesystems have no write-compatibility result. [Path-by-path support matrix](DIRECTORY-DISCOVERY.md)

## Storage core and PowerShell utilities

| Configuration or behavior | Evidence |
| --- | --- |
| Windows x64, MSVC x64 DLL | Passed C++ import-library caller and 64-bit Python ABI and fixture suites |
| Windows x64 running x86 processes | Passed x86 C++ caller and 32-bit Python ABI and fixture suites against the x86 DLL |
| PowerShell 7.7.1 x64, local Windows filesystem | Passed isolated install, preview, apply, backup, repeat apply and restore |
| PowerShell 7.4+ x86 | Wrapper selects DLL by process architecture. A 32-bit PowerShell host was not exercised in CSFIX-001 |
| 32-bit Windows operating system, ARM64, other OS versions and filesystems | Untested by this mission |
| PowerShell 5.1 | Detected on the workstation. The file utilities require PowerShell 7.4 or newer |
| Legacy tab-separated VDF and older space-separated imports | Accepted by the core. Tests checked emitted tabs, structural CRLF and preserved quoted values |
| Original game cycle and second CS installation | User-reported before this mission. CSFIX-001 exercised isolated file copies |
| Live browser visibility, network reachability, arbitrary game builds | Untested by CSFIX-001 |

The calling process determines DLL architecture. A 64-bit external importer can manage a VDF used by a 32-bit game because they exchange file bytes. The ABI is specific to CSFIX. It makes no compatibility claim for `revSrvBrowser.dll`, `CreateInterface`, Steam internals or matchmaking.

The accepted document has exactly two sections and the supported record fields. The core retains opaque name bytes including invalid UTF-8. DNS names, IPv6, other KeyValues dialects and embedded literal double quotes fall outside this release. [Format and limits](VDF-FORMAT.md)

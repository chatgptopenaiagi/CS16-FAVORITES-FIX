# Roadmap

The current release covers external storage and recovery for the documented VDF schema. Future work depends on evidence from additional configurations.

Version 1.3.0 delivered a standalone native GUI, CLI automation, multi-installation discovery and verified file recovery. Further Steam coverage requires owner-authorized evidence identifying the active store and the effects of cloud synchronization. Native shell-picker interaction and additional operating-system versions remain candidates for manual testing.

| Candidate | Evidence required |
| --- | --- |
| Additional legacy browser variants | A version identifier, authorized byte-level observations and a synthetic fixture that reproduces the difference |
| Broader Windows coverage | Architecture-matched execution receipts on additional OS builds and a 32-bit PowerShell host |
| New metadata fields | Examples establishing meaning, preservation rules and behavior under duplicate endpoints |
| In-game visibility on additional installations | An owner-authorized isolated copy and recorded before/after counts across a normal game cycle |
| Signed native packages | A defined signing identity and key-management process |

Changes to authentication, protection components, game DLL replacement and Steam interfaces are outside the storage project's scope.

# Windows installer and recovery

Download the v1.3.0 Windows ZIP from the private release and extract it to a tools folder. Run `CSFIX-SETUP.exe` on x64 Windows or `CSFIX-SETUP-x86.exe` with an x86 Windows process. Each executable contains the C++ storage engine and its MSVC runtime. The program runs as the current user, reads the selected file on demand and exits when closed.

Use an isolated copy for the first preview, apply and restore. The GUI and command line operate on the selected **existing** configuration. A missing file, unsupported schema or ambiguous store has a diagnostic. Repair means normalizing supported VDF and removing duplicate favorites. A compatible source is required.

## Changed writes

1. CSFIX validates the VDF, stages the proposed bytes in memory and checks a round trip through ABI 1. Existing metadata wins on an endpoint collision. New VDF-imported favorites retain their metadata; donor history is counted and excluded.
2. Apply checks for running `hl.exe`, `hl1.exe`, `cstrike.exe` and `cs16.exe` under the selected root. It takes the per-store exclusive `.csfix.lock` and checks the source hash. The GUI applies its approved snapshot. For CLI automation provide both preview hashes.
3. A changed operation writes a uniquely named sibling backup, flushes it, rereads it and checks its SHA-256 **before replacing the target**. It also flushes and verifies the sibling staging file.
4. CSFIX checks the game processes and source again. Windows replaces the file on the same volume. CSFIX verifies the result, the displaced preimage and the backup, then removes the verified redundant preimage. [Windows replacement semantics](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew)

## Recovery after a failure

Keep the reported backup and both hashes. Backups have the form `<original name>.csfix-<32 hex>.<source SHA-256>.bak`. A restore validates the backup name, location, content digest and VDF; it preserves the backup's exact bytes, including duplicate records. Previously created PowerShell backups use the v1.2 restore utility. [PowerShell instructions](INSTALLATION.md)

A sharing violation during replacement leaves the verified backup available. If Windows reports a partially moved target, CSFIX attempts to return the verified displaced file to a vacant target name. Inspect the target, `.bak` and any `.previous` file if verification fails. Closing another writer and retrying an unchanged source is safe.

Abrupt termination after staging can leave a `.tmp` and verified `.bak`. The operating system releases the process-owned lock. CSFIX ignores orphan staging files during discovery and on retry. If the target is missing or malformed, preserve its remaining bytes and use a verified backup for manual recovery with the game closed. Physical power loss and failing media have different durability guarantees and were not simulated.

See [GUI](GUI.md), [CLI](CLI.md), [discovery](DIRECTORY-DISCOVERY.md) and [the supported schema](VDF-FORMAT.md).

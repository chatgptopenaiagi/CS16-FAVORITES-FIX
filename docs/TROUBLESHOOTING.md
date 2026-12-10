# Troubleshooting

In the native GUI, select a row to read its diagnostic. Missing stores require an existing compatible VDF. Multiple compatible stores require an explicit selection. Open the config directory to inspect the target and its backups. A failed replacement reports the verified backup location. Normal restore accepts a backup from the same native store. See [native recovery](INSTALLER.md) and [CLI exit codes](CLI.md).

| Symptom | What to check |
| --- | --- |
| Missing `config/serverbrowser.vdf` | Pass the installation directory containing `config` to `-GameRoot`. For a test, copy the file to the same relative location under a disposable root. |
| Integrity check fails or an entry is missing | Compare the package with the manifest in the intended commit. Rebuild or extract a complete package to a new tools directory. |
| Native load fails | Match the caller's bitness to the DLL. Check the two architecture-specific filenames and run the corresponding Python test. |
| Code 2 | Inspect an escaped copy for unknown fields, missing keys, duplicate sections, malformed braces, NUL or a name longer than 64 bytes. Keep the original file for diagnosis. |
| Code 3 | Check IPv4 syntax, port range, separators and length of a new generated name. Remove list headers or comments. |
| Code 4 or 5 | For code 4, size again and allocate the reported bytes. For code 5, check document, list and entry limits. [Format limits](VDF-FORMAT.md) |
| The apply digest differs from the preview | The VDF or server list has changed. Generate and review a fresh preview. |
| Game running, lock conflict or access denied | Close the target game and other writers. Allow an active CSFIX operation to finish. Inspect a persistent lock before removing it. Verify the current user can create files beside the VDF. |
| Restoration refuses a backup | Use the backup beside the same target and the digest from the original apply/restore receipt. A moved or edited file requires independent review. |
| On-disk verification failed | Keep the target and the reported backup. Compare their digests with the receipt before choosing the preimage to restore. |
| File accepted but a server is absent in the UI | Confirm the game reads this installation's VDF and inspect its contents after a normal game exit. Browser behavior and online reachability require separate verification. |

Keep private inputs local. To report a reproducible defect, reduce it to synthetic addresses, preserve the relevant byte layout and include the return code and compiler/host bitness.

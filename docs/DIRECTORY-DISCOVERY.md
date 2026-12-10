# Finding an installation and its storage

Discovery reports candidates. A filename or directory name alone cannot identify which file a particular game build actively reads. For every candidate CSFIX reads a bounded file and calls the storage parser before offering writes. Unsupported rows carry a diagnostic and have their write controls disabled.

| Existing path relative to the selected game | Evidence and scope |
| --- | --- |
| `config/serverbrowser.vdf` | Both named local installations validated in read-only inspection. Fixture copies, synthetic layouts, Unicode paths and native writes were exercised. |
| `config/rev_ServerBrowser.vdf` | A second compatible store was observed alongside the first in one local installation. Selection and isolation were tested using synthetic data. Active use by that game is unverified. |
| `platform/config/ServerBrowser.vdf` | Supported **only** for the documented favorites schema. The two real files examined were rejected. A synthetic compatible file passed. |
| Steam App 10 with one of these game-local stores | Synthetic Steam root, external library, App 10 manifest and game-local VDF tested. Live Steam-client behavior remains untested. |
| Steam account-wide `userdata/<id>/7/remote/serverbrowser_hist.vdf` | Read-only diagnostic for an App 10 installation lacking compatible local storage. Account/cloud synchronization and shared stores are unsupported for writes. |

The two executable architectures use wide Win32 paths. They look for Steam registration under the current user and local machine, check both registry views, and enumerate fixed/removable drive letters. Discovery inspects the drive root and direct children, immediate installation folders under `Games`, `Portable` and `PortableApps`, and conventional Steam locations. It reads Steam's `steamapps/libraryfolders.vdf`, `appmanifest_10.acf` and immediate folders under `steamapps/common`. An unavailable library generates a diagnostic; other registered libraries can still be inspected.

Folder matching uses a candidate VDF or game markers such as `cstrike/liblist.gam`. Discovery has bounded search depth. For a deeply nested installation, use the GUI folder picker or pass the exact `--game-root`. For a known container use `--scan-root`; for a Steam client or library use `--steam-root`. Explicit search roots replace the default host scan for that invocation.

CLI operations automatically select a sole compatible store. Multiple compatible stores require `--store` with one of the relative paths above. Game-root resolution rejects reparse-point paths and network targets. Windows permissions must allow creating a backup and replacing the target. Future distributions require an existing supported path and a valid VDF schema; any other storage layout needs separate evidence.

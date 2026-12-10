# Command-line reference

With no arguments, CSFIX opens the GUI. File operations print one UTF-8 JSON object; discovery prints an array. Errors are JSON on stderr. Exit codes are 0 for success, 1 for an operation or filesystem failure and 2 for invalid usage. `--help` and `--version` print plain text. The executable uses the Windows GUI subsystem. Capture stdout through a pipeline or a process API that waits for exit when scripting.

```text
CSFIX-SETUP.exe --help
CSFIX-SETUP.exe --version
CSFIX-SETUP.exe --discover [--scan-root DIR ...] [--steam-root DIR ...]
CSFIX-SETUP.exe --gui [--game-root DIR | discovery search options]
CSFIX-SETUP.exe --game-root DIR [--store RELATIVE] (--preview | --apply) [--servers FILE]
CSFIX-SETUP.exe --game-root DIR [--store RELATIVE] --restore BACKUP [--preview | --apply]
```

Repeat `--scan-root` or `--steam-root` for additional locations. `--servers` accepts UTF-8/ASCII TXT addresses (optional UTF-8 BOM) or a complete compatible VDF. Omit it to repair the current favorites. `--restore` previews unless `--apply` is supplied. Changed restores also create backups.

Both apply modes accept `--expect-source HEX` and `--expect-result HEX`. Each pins an independent SHA-256 value. The following PowerShell sequence checks process status before using its output.

```powershell
$exe = '.\CSFIX-SETUP.exe'
$target = @('--game-root','D:\Games\Counter-Strike')
$inputArgs = @('--servers','.\project\examples\synthetic-servers.txt')
$p = & $exe @target @inputArgs --preview | ConvertFrom-Json
if ($LASTEXITCODE) { throw 'Preview failed' }
$p | Format-List
# After reviewing the preview and closing this game:
$a = & $exe @target @inputArgs --apply --expect-source $p.source_sha256 --expect-result $p.result_sha256 | ConvertFrom-Json
if ($LASTEXITCODE) { throw 'Apply failed' }
if ($a.backup) {
    $r = & $exe @target --restore $a.backup | ConvertFrom-Json
    if ($LASTEXITCODE) { throw 'Restore preview failed' }
    & $exe @target --restore $a.backup --apply --expect-source $r.source_sha256 --expect-result $r.result_sha256 | Out-Host
    if ($LASTEXITCODE) { throw 'Restore failed' }
}
```

If a root contains two compatible stores, append e.g. `@('--store','config/serverbrowser.vdf')` to `$target` after confirming the desired row in discovery. Use `--game-root` for each distinct installation. Results include `current` (raw favorites before), `favorites` (records after), `history`, `added`, `existing_duplicates`, `import_duplicates` and `excluded_import_history`. On a restore the final count describes the backup's exact records. `changed` compares the two byte digests, including in preview mode. A no-op apply returns `backup: null`.

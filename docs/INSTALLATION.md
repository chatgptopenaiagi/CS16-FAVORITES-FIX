# Install, preview, apply and restore

For the standalone executable, see [Windows installer and recovery](INSTALLER.md). The instructions below cover the separately retained PowerShell utilities and their v1.2-format backups.

Use Windows and PowerShell 7.4 or newer. The checkout already contains the two architecture-specific DLLs in `bin` and a runtime manifest. You can run the utilities from the checkout or install a verified copy in a new directory outside the game.

```powershell
.\Install-CS16Favorites.ps1 -Destination "$env:LOCALAPPDATA\CS16-Favorites-Tools"
Set-Location "$env:LOCALAPPDATA\CS16-Favorites-Tools"
```

The installer checks the manifest, copies the scripts, ABI header, DLLs and import libraries to a staging directory, checks them again and renames the directory into place. Choose a new destination for an upgrade. Installation is per directory and requires no service or restart.

## Preview with an isolated copy

Place a copy of the current VDF at `config\serverbrowser.vdf` under a disposable root. A root may contain spaces or brackets. Use a direct local path without junctions or symlinks. The default game root is `C:\Games\Counter-Strike`. Supply `-GameRoot` explicitly when working with multiple installations.

```powershell
$game = 'D:\Test copies\Counter-Strike'
$list = 'D:\Imports\servers.txt'
$preview = .\Import-CS16Favorites.ps1 -GameRoot $game -ServerList $list
$preview | Format-List
```

The list is a text file containing numeric endpoints separated by spaces, tabs or line breaks. For a test, use `192.0.2.10:27015`. Omit `-ServerList` to process the existing favorites alone. Review `Favorites`, `History`, `Output` and both digests. The preview file is in the user's temp directory and may contain private history.

## Apply the reviewed result

Close the target game normally and stop other writers to its VDF. Use the same game root and list you previewed.

```powershell
$argsForApply = @{
    GameRoot = $game
    ServerList = $list
    ExpectedSourceSHA256 = $preview.SourceSHA256
    ExpectedOutputSHA256 = $preview.SHA256
    Apply = $true
}
$applied = .\Import-CS16Favorites.ps1 @argsForApply
$applied | Format-List Output, SHA256, Backup, BackupSHA256
```

Keep the returned backup path and digest together. When the bytes already match, `Backup` is empty and the utility skips replacement. A changed write saves the previous file beside the target as `serverbrowser.vdf.<32 hex digits>.bak`. Each installation has its own backup history.

## Restore an exact preimage

Use the digest recorded at apply time. Restore first previews the hashes. Add `-Apply` to perform the replacement.

```powershell
$undo = @{
    GameRoot = $game
    Backup = $applied.Backup
    BackupSHA256 = $applied.BackupSHA256
}
.\Restore-CS16Favorites.ps1 @undo
$restored = .\Restore-CS16Favorites.ps1 @undo -Apply
$restored | Format-List
```

Restore accepts a CSFIX backup alongside this target, verifies its digest and writes its exact bytes. If the current bytes differ, the restore creates a new backup of the displaced file. Retain backups until you have verified the outcome. The tool can restore only history that exists in the selected backup.

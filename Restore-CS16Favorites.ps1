#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$GameRoot = 'C:\Games\Counter-Strike',
    [Parameter(Mandatory)][string]$Backup,
    [Parameter(Mandatory)][ValidatePattern('^[0-9a-fA-F]{64}$')][string]$BackupSHA256,
    [switch]$Apply
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'CS16-Files.ps1')
$target = Get-CS16Target $GameRoot
$path = Get-CS16Path $Backup
if ([IO.Path]::GetDirectoryName($target) -ne [IO.Path]::GetDirectoryName($path) -or
    [IO.Path]::GetFileName($path) -notmatch '^serverbrowser\.vdf\.[0-9a-f]{32}\.bak$' -or
    ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Select a CSFIX backup beside the target VDF.'
}
$bytes = Read-CS16Bytes $path 4MB
if ((Get-CS16Digest $bytes) -ne $BackupSHA256) { throw 'Backup digest mismatch.' }
$currentHash = Get-CS16Digest (Read-CS16Bytes $target 4MB)
$undo = $null
if ($Apply) { $undo = Set-CS16Bytes $target $currentHash $bytes }
[pscustomobject]@{
    Mode = if ($Apply) {'Restore'} else {'Restore preview'}
    Target = $target
    SourceSHA256 = $currentHash
    SHA256 = $BackupSHA256
    Backup = $undo
    BackupSHA256 = if ($undo) { $currentHash }
}

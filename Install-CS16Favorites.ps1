#requires -Version 7.4
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'CS16-Files.ps1')
Test-CS16Package $PSScriptRoot
$dest = Get-CS16Path $Destination
if (Test-Path -LiteralPath $dest) { throw 'Choose a new external tools directory.' }
$parent = [IO.Path]::GetDirectoryName($dest)
if (![IO.Directory]::Exists($parent)) { throw 'Destination parent must exist.' }
for ($ancestor = $parent; $ancestor; $ancestor = [IO.Path]::GetDirectoryName($ancestor)) {
    if ([IO.File]::GetAttributes($ancestor) -band [IO.FileAttributes]::ReparsePoint) {
        throw 'Choose a direct installation path.'
    }
    if ([IO.File]::Exists((Join-Path $ancestor 'hl.exe')) -or
        [IO.File]::Exists((Join-Path $ancestor 'config\serverbrowser.vdf'))) {
        throw 'Choose a tools directory outside the game installation.'
    }
}
$stage = Join-Path $parent ('.csfix-install-' + [Guid]::NewGuid().ToString('N'))
[void](New-Item -ItemType Directory -Path $stage)
try {
    foreach ($name in @('SHA256SUMS') + @(Get-CS16PackageFiles)) {
        $to = Join-Path $stage $name
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
        [IO.File]::Copy((Join-Path $PSScriptRoot $name), $to)
    }
    Test-CS16Package $stage
    [IO.Directory]::Move($stage, $dest)
} finally {
    if ([IO.Directory]::Exists($stage) -and [IO.Path]::GetDirectoryName($stage) -eq $parent -and
        [IO.Path]::GetFileName($stage) -match '^\.csfix-install-[0-9a-f]{32}$') {
        [IO.Directory]::Delete($stage, $true)
    }
}
[pscustomobject]@{ Destination = $dest }

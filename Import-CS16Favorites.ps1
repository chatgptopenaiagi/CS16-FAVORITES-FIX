#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$GameRoot = 'C:\Games\Counter-Strike',
    [string]$ServerList,
    [switch]$Apply,
    [ValidatePattern('^[0-9a-fA-F]{64}$')][string]$ExpectedSourceSHA256,
    [ValidatePattern('^[0-9a-fA-F]{64}$')][string]$ExpectedOutputSHA256
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'CS16-Files.ps1')
$target = Get-CS16Target $GameRoot
Test-CS16Package $PSScriptRoot
$arch = [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture.ToString().ToLowerInvariant()
if ($arch -notin 'x64','x86') { throw "Unsupported process architecture $arch" }
$dll = Join-Path $PSScriptRoot "bin\CS16FavoritesCore-$arch.dll"
$source = Read-CS16Bytes $target 4MB
$sourceHash = Get-CS16Digest $source
if ($ExpectedSourceSHA256 -and $sourceHash -ne $ExpectedSourceSHA256) {
    throw 'Source digest differs from the requested revision.'
}
$list = [byte[]]::new(0)
if ($ServerList) { $list = Read-CS16Bytes (Get-CS16Path $ServerList) 128KB }
$typeName = 'CS16Core_' + [Guid]::NewGuid().ToString('N')
$quotedDll = $dll.Replace('"','""')
$native = Add-Type -PassThru -TypeDefinition @"
using System.Runtime.InteropServices;
public static class $typeName {
    [DllImport(@"$quotedDll", CallingConvention=CallingConvention.Cdecl, ExactSpelling=true)]
    public static extern uint cs16_abi_version();
    [DllImport(@"$quotedDll", CallingConvention=CallingConvention.Cdecl, ExactSpelling=true)]
    public static extern int cs16_merge(byte[] vdf, uint vdfLength, byte[] list, uint listLength,
        [Out] byte[] output, uint capacity, out uint size, out uint favorites, out uint history);
}
"@
if ($native::cs16_abi_version() -ne 1) { throw 'Unexpected native ABI version.' }
[uint32]$size = 0
[uint32]$favorites = 0
[uint32]$history = 0
$rc = $native::cs16_merge($source,$source.Length,$list,$list.Length,$null,0,
                          [ref]$size,[ref]$favorites,[ref]$history)
if ($rc) { throw "Merge rejected input (code $rc). See docs/ARCHITECTURE.md." }
$output = [byte[]]::new($size)
$rc = $native::cs16_merge($source,$source.Length,$list,$list.Length,$output,$output.Length,
                          [ref]$size,[ref]$favorites,[ref]$history)
if ($rc -or $size -ne $output.Length) { throw "Merge failed (code $rc)." }
[uint32]$secondSize = 0
[uint32]$secondFavorites = 0
[uint32]$secondHistory = 0
$check = [byte[]]::new($size)
$rc = $native::cs16_merge($output,$size,$list,$list.Length,$check,$size,
                          [ref]$secondSize,[ref]$secondFavorites,[ref]$secondHistory)
$newHash = Get-CS16Digest $output
if ($ExpectedOutputSHA256 -and $newHash -ne $ExpectedOutputSHA256) {
    throw 'Output digest differs from the requested preview.'
}
if ($rc -or $secondSize -ne $size -or $secondFavorites -ne $favorites -or
    $secondHistory -ne $history -or (Get-CS16Digest $check) -ne $newHash) {
    throw 'Round-trip verification failed.'
}
$backup = $null
if ($Apply) {
    $backup = Set-CS16Bytes $target $sourceHash $output
    $resultPath = $target
} else {
    $resultPath = Join-Path ([IO.Path]::GetTempPath()) "Preview-$([Guid]::NewGuid().ToString('N')).vdf"
    Write-CS16New $resultPath $output
}
[pscustomobject]@{
    Mode = if ($Apply) {'Apply'} else {'Preview'}
    Favorites = $favorites
    History = $history
    Bytes = $size
    Output = $resultPath
    SHA256 = $newHash
    SourceSHA256 = $sourceHash
    Backup = $backup
    BackupSHA256 = if ($backup) { $sourceHash }
    ABI = 1
}

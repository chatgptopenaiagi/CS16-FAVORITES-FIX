#requires -Version 7.4
# Shared by the external Windows utilities. All file arguments are literal paths.
function Get-CS16Path([string]$Path) {
    $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path)
}

function Get-CS16PackageFiles {
    'Import-CS16Favorites.ps1', 'Restore-CS16Favorites.ps1', 'Install-CS16Favorites.ps1',
    'CS16-Files.ps1', 'src/favorites.h', 'bin/CS16FavoritesCore-x64.dll',
    'bin/CS16FavoritesCore-x64.lib', 'bin/CS16FavoritesCore-x86.dll', 'bin/CS16FavoritesCore-x86.lib'
}

function Test-CS16Package([string]$Root) {
    $expected = @(Get-CS16PackageFiles)
    $found = @{}
    foreach ($line in [IO.File]::ReadAllLines((Join-Path $Root 'SHA256SUMS'))) {
        if ($line -cnotmatch '^([0-9a-f]{64})  ([A-Za-z0-9./-]+)$') { throw 'Malformed SHA256SUMS.' }
        $digest, $name = $Matches[1], $Matches[2]
        if ($expected -cnotcontains $name -or $found.ContainsKey($name)) { throw 'Unexpected manifest entry.' }
        $actual = (Get-FileHash -LiteralPath (Join-Path $Root $name) -Algorithm SHA256).Hash
        if ($actual -ne $digest) { throw "Integrity check failed for $name" }
        $found[$name] = $true
    }
    if ($found.Count -ne $expected.Count) { throw 'Incomplete SHA256SUMS.' }
}

function Get-CS16Target([string]$GameRoot) {
    if (!$IsWindows) { throw 'The file utilities require Windows.' }
    $target = Join-Path (Get-CS16Path $GameRoot) 'config\serverbrowser.vdf'
    if (![IO.File]::Exists($target)) { throw "Missing $target" }
    for ($path = $target; $path; $path = [IO.Path]::GetDirectoryName($path)) {
        if ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint) {
            throw "Choose a direct path without a reparse point at $path"
        }
    }
    $target
}

function Read-CS16Bytes([string]$Path, [long]$Limit) {
    $file = [IO.File]::OpenRead($Path)
    try {
        if ($file.Length -gt $Limit) { throw "File exceeds the $Limit-byte limit." }
        $bytes = [byte[]]::new([int]$file.Length)
        $file.ReadExactly($bytes, 0, $bytes.Length)
        return ,$bytes
    } finally { $file.Dispose() }
}

function Get-CS16Digest([byte[]]$Bytes) {
    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Bytes))
}

function Write-CS16New([string]$Path, [byte[]]$Bytes) {
    $file = [IO.File]::Open($Path, 'CreateNew', 'Write', 'None')
    try {
        $file.Write($Bytes, 0, $Bytes.Length)
        $file.Flush($true)
    } finally { $file.Dispose() }
}

function Set-CS16Bytes([string]$Target, [string]$OriginalHash, [byte[]]$Bytes) {
    # DeleteOnClose releases the cooperating-writer lock even if PowerShell exits.
    $lock = [IO.FileStream]::new("$Target.csfix.lock", 'CreateNew', 'ReadWrite', 'None',
                                 1, [IO.FileOptions]::DeleteOnClose)
    try {
        $gameRoot = [IO.Path]::GetDirectoryName([IO.Path]::GetDirectoryName($Target))
        $gamePrefix = [IO.Path]::TrimEndingDirectorySeparator($gameRoot) + [IO.Path]::DirectorySeparatorChar
        foreach ($process in Get-Process -Name hl,cstrike,cs16 -ErrorAction SilentlyContinue) {
            $executable = $process.Path
            if (!$executable -or $executable.StartsWith($gamePrefix, [StringComparison]::OrdinalIgnoreCase)) {
                throw 'Close Counter-Strike before changing its VDF.'
            }
        }
        $currentHash = (Get-FileHash -LiteralPath $Target -Algorithm SHA256).Hash
        if ($currentHash -ne $OriginalHash) { throw 'VDF changed during analysis. Preview again.' }
        $newHash = Get-CS16Digest $Bytes
        if ($newHash -eq $currentHash) { return }
        $tag = [Guid]::NewGuid().ToString('N')
        $temp = "$Target.$tag.tmp"
        $backup = "$Target.$tag.bak"
        try {
            Write-CS16New $temp $Bytes
            if ((Get-FileHash -LiteralPath $Target).Hash -ne $OriginalHash) { throw 'VDF changed during staging.' }
            [IO.File]::Replace($temp, $Target, $backup)
            if ((Get-FileHash -LiteralPath $backup).Hash -ne $OriginalHash -or
                (Get-FileHash -LiteralPath $Target).Hash -ne $newHash) {
                throw "Replacement verification failed. Inspect target and saved preimage at $backup"
            }
        } finally { if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) } }
        $backup
    } finally { $lock.Dispose() }
}

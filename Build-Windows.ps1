#requires -Version 7.4
[CmdletBinding()]
param([string]$OutputRoot = (Join-Path $PSScriptRoot 'out'), [string]$VisualStudioPath)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'CS16-Files.ps1')
$root = Get-CS16Path $OutputRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$instances = & $vswhere -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json | ConvertFrom-Json
if ($VisualStudioPath) {
    $instances = @($instances | Where-Object installationPath -eq (Get-CS16Path $VisualStudioPath))
}
$instance = $instances | Sort-Object { [version]$_.installationVersion } -Descending | Select-Object -First 1
if (!$instance) { throw 'An installed Visual Studio with MSVC x86/x64 tools is required.' }
$vs = $instance.installationPath
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (!(Test-Path -LiteralPath $cmake)) { $cmake = (Get-Command cmake -CommandType Application).Source }
$ctest = Join-Path ([IO.Path]::GetDirectoryName($cmake)) 'ctest.exe'
$generator = switch (([version]$instance.installationVersion).Major) {
    18 {'Visual Studio 18 2026'}
    17 {'Visual Studio 17 2022'}
    default { throw 'Use Visual Studio 2022 or 2026.' }
}
$package = Join-Path $root 'package'
foreach ($arch in 'Win32','x64') {
    $build = Join-Path $root "build-$arch"
    & $cmake -S $PSScriptRoot -B $build -G $generator "-DCMAKE_GENERATOR_INSTANCE=$vs" -A $arch -DBUILD_TESTING=ON
    if ($LASTEXITCODE) { throw "Configure failed for $arch" }
    & $cmake --build $build --config Release --parallel
    if ($LASTEXITCODE) { throw "Build failed for $arch" }
    & $ctest --test-dir $build -C Release --output-on-failure --no-tests=error
    if ($LASTEXITCODE) { throw "Native test failed for $arch" }
    & $cmake --install $build --config Release --prefix $package
    if ($LASTEXITCODE) { throw "Install failed for $arch" }
}
$lines = foreach ($name in Get-CS16PackageFiles) {
    $path = Join-Path $package $name
    if (!$name.StartsWith('bin/')) {
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
        [IO.File]::Copy((Join-Path $PSScriptRoot $name), $path, $true)
    }
    '{0}  {1}' -f (Get-FileHash -LiteralPath $path).Hash.ToLowerInvariant(), $name
}
[IO.File]::WriteAllText((Join-Path $package 'SHA256SUMS'), ($lines -join [char]10) + [char]10)
Test-CS16Package $package
$installerHashes = foreach ($name in 'CSFIX-SETUP.exe','CSFIX-SETUP-x86.exe') {
    '{0}  {1}' -f (Get-FileHash -LiteralPath (Join-Path $package $name)).Hash.ToLowerInvariant(), $name
}
[IO.File]::WriteAllText((Join-Path $package 'INSTALLER-SHA256SUMS'), ($installerHashes -join [char]10) + [char]10)
Write-Output "Verified package at $package"

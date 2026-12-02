<#
.SYNOPSIS
    Builds Fractal. Output: build\<Config>\Fractal.exe (with shaders, Modules and DLLs next to it).

.PARAMETER Config
    Release (default) or Debug.

.PARAMETER Run
    Start the app after a successful build.
#>
[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug', 'RelWithDebInfo')]
    [string]$Config = 'Release',
    [switch]$Run
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

Push-Location $Root
try {
    if (-not (Test-Path 'build\CMakeCache.txt')) {
        & cmake -S . -B build -A x64
        if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
    }
    & cmake --build build --config $Config --parallel
    if ($LASTEXITCODE -ne 0) { throw 'Build failed' }

    $exe = Join-Path $Root "build\$Config\Fractal.exe"
    Write-Host "`nBuilt: $exe" -ForegroundColor Green
    if ($Run) {
        Push-Location (Split-Path $exe)
        try { & $exe } finally { Pop-Location }
    }
} finally { Pop-Location }

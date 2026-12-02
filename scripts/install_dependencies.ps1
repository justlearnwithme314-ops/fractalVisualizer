<#
.SYNOPSIS
    Installs everything needed to build and run Fractal on a Windows PC.

.DESCRIPTION
    1. Checks for Git, CMake and the MSVC C++ toolchain; installs missing ones with winget.
    2. Downloads a prebuilt FFmpeg (LGPL, shared) into third_party\ffmpeg  (YouTube / video support).
    3. Installs yt-dlp (used at runtime to resolve YouTube URLs).
    4. Runs the CMake configure step, which downloads the source dependencies
       (GLFW, GLEW, Dear ImGui, PortAudio, nlohmann/json) into build\_deps.

    Run from anywhere:
        powershell -ExecutionPolicy Bypass -File scripts\install_dependencies.ps1

.PARAMETER NoFFmpeg
    Skip FFmpeg download. The app still builds, just without video/YouTube streaming.

.PARAMETER NoYtDlp
    Skip installing yt-dlp.

.PARAMETER NoConfigure
    Only install tools/binaries; do not run the CMake configure step.

.PARAMETER Force
    Re-download FFmpeg even if third_party\ffmpeg already exists.
#>
[CmdletBinding()]
param(
    [switch]$NoFFmpeg,
    [switch]$NoYtDlp,
    [switch]$NoConfigure,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # makes Invoke-WebRequest much faster

$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$ThirdParty = Join-Path $Root 'third_party'

function Write-Step($msg) { Write-Host "`n==> $msg" -ForegroundColor Cyan }
function Write-Ok($msg)   { Write-Host "    [ok] $msg" -ForegroundColor Green }
function Write-Warn2($msg){ Write-Host "    [!]  $msg" -ForegroundColor Yellow }

function Test-Command($name) { return [bool](Get-Command $name -ErrorAction SilentlyContinue) }

function Update-SessionPath {
    $machine = [Environment]::GetEnvironmentVariable('Path', 'Machine')
    $user    = [Environment]::GetEnvironmentVariable('Path', 'User')
    $env:Path = "$machine;$user"
}

function Install-WithWinget($id, $extraArgs = @()) {
    if (-not (Test-Command 'winget')) {
        throw "winget is not available. Install '$id' manually and re-run this script."
    }
    Write-Host "    installing $id via winget..."
    $wingetArgs = @('install', '--id', $id, '-e', '--accept-package-agreements', '--accept-source-agreements') + $extraArgs
    & winget @wingetArgs
    if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne -1978335189) {   # -1978335189 = already installed
        throw "winget failed to install $id (exit code $LASTEXITCODE)"
    }
    Update-SessionPath
}

function Find-MSVC {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { return $null }
    $path = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($path) { return $path.Trim() }
    return $null
}

# -----------------------------------------------------------------------------
Write-Step 'Checking build tools'

if (Test-Command 'git') { Write-Ok "git $((git --version) -replace 'git version ','')" }
else { Install-WithWinget 'Git.Git'; Write-Ok 'git installed' }

if (Test-Command 'cmake') { Write-Ok ((cmake --version | Select-Object -First 1)) }
else { Install-WithWinget 'Kitware.CMake'; Write-Ok 'cmake installed' }

$msvc = Find-MSVC
if ($msvc) {
    Write-Ok "MSVC C++ tools found in $msvc"
} else {
    Write-Warn2 'No Visual Studio C++ toolchain found - installing VS 2022 Build Tools (this takes a while)'
    Install-WithWinget 'Microsoft.VisualStudio.2022.BuildTools' @(
        '--override',
        '--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended'
    )
    $msvc = Find-MSVC
    if (-not $msvc) { throw 'MSVC still not found after installation. Open the Visual Studio Installer and add "Desktop development with C++".' }
    Write-Ok "MSVC installed in $msvc"
}

# -----------------------------------------------------------------------------
if (-not $NoFFmpeg) {
    Write-Step 'FFmpeg (video / YouTube streaming)'
    $ffDir = Join-Path $ThirdParty 'ffmpeg'
    if ((Test-Path (Join-Path $ffDir 'include\libavformat\avformat.h')) -and -not $Force) {
        Write-Ok "already present in $ffDir"
    } else {
        $api = 'https://api.github.com/repos/BtbN/FFmpeg-Builds/releases/latest'
        $release = Invoke-RestMethod -Uri $api -Headers @{ 'User-Agent' = 'Fractal-setup' }
        # Pick the newest stable LGPL shared build, e.g. ffmpeg-n9.1-latest-win64-lgpl-shared-9.1.zip
        $asset = $release.assets |
            Where-Object { $_.name -match '^ffmpeg-n(\d+)\.(\d+)-latest-win64-lgpl-shared-.*\.zip$' } |
            Sort-Object { [int]($_.name -replace '^ffmpeg-n(\d+)\.(\d+).*','$1') * 100 + [int]($_.name -replace '^ffmpeg-n(\d+)\.(\d+).*','$2') } -Descending |
            Select-Object -First 1
        if (-not $asset) { throw 'Could not find an FFmpeg LGPL shared build in the BtbN release.' }

        $tmp = Join-Path ([IO.Path]::GetTempPath()) ("fractal-ffmpeg-" + [guid]::NewGuid())
        New-Item -ItemType Directory -Force $tmp | Out-Null
        $zip = Join-Path $tmp $asset.name
        Write-Host "    downloading $($asset.name) ($([math]::Round($asset.size / 1MB)) MB)..."
        Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zip -UseBasicParsing
        Write-Host '    extracting...'
        Expand-Archive -Path $zip -DestinationPath $tmp -Force
        $extracted = Get-ChildItem $tmp -Directory | Select-Object -First 1
        if (Test-Path $ffDir) { Remove-Item -Recurse -Force $ffDir }
        New-Item -ItemType Directory -Force $ThirdParty | Out-Null
        Move-Item $extracted.FullName $ffDir
        Remove-Item -Recurse -Force $tmp
        Write-Ok "installed to $ffDir"
    }
}

# -----------------------------------------------------------------------------
if (-not $NoYtDlp) {
    Write-Step 'yt-dlp (resolves YouTube URLs at runtime)'
    if (Test-Command 'yt-dlp') { Write-Ok "yt-dlp $(yt-dlp --version)" }
    else {
        try { Install-WithWinget 'yt-dlp.yt-dlp'; Write-Ok 'yt-dlp installed' }
        catch { Write-Warn2 "yt-dlp not installed ($_). YouTube URLs will not work; direct video URLs/files still will." }
    }
}

# -----------------------------------------------------------------------------
if (-not $NoConfigure) {
    Write-Step 'Configuring CMake project (downloads GLFW, GLEW, ImGui, PortAudio, json)'
    Push-Location $Root
    try {
        & cmake -S . -B build -A x64
        if ($LASTEXITCODE -ne 0) { throw "CMake configure failed (exit code $LASTEXITCODE)" }
    } finally { Pop-Location }
    Write-Ok 'configured into build\'
}

Write-Host "`nAll dependencies are installed." -ForegroundColor Green
Write-Host "Build with:  powershell -ExecutionPolicy Bypass -File scripts\build.ps1"

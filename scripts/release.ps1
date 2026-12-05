<#
.SYNOPSIS
    Builds Fractal (Release), packages a portable Windows x64 ZIP + SHA-256 (in out\),
    commits & pushes source changes, and publishes a GitHub Release.

.EXAMPLES
    .\scripts\release.ps1 -Version v1.0.0
    .\scripts\release.ps1 -Version v1.0.0 -SkipBuild
    .\scripts\release.ps1 -Version v1.0.0 -NoGitPush
    .\scripts\release.ps1 -Version v1.0.0 -NoUpload
#>
[CmdletBinding()]
param(
    [string]$Version = 'v1.0.0',
    [string]$Title = '',
    [string]$Notes = '',
    [switch]$SkipBuild,
    [switch]$NoGitPush,
    [switch]$NoUpload
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

if (-not $Version.StartsWith('v')) {
    $Version = "v$Version"
}
if ([string]::IsNullOrWhiteSpace($Title)) {
    $Title = "Fractal $Version (Windows x64)"
}

$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$BuildDir = Join-Path $Root 'build\Release'
$ExePath = Join-Path $BuildDir 'Fractal.exe'
$OutDir = Join-Path $Root 'out'
$PackageName = "Fractal-$Version-win64"
$StageRoot = Join-Path $OutDir 'stage'
$StageDir = Join-Path $StageRoot $PackageName
$ZipPath = Join-Path $OutDir "$PackageName.zip"
$ShaPath = "$ZipPath.sha256"

function Write-Step([string]$msg) {
    Write-Host "`n==> $msg" -ForegroundColor Cyan
}

# 1. Build Release binary (unless -SkipBuild)
if (-not $SkipBuild) {
    Write-Step 'Building Fractal (Release)'
    & (Join-Path $PSScriptRoot 'build.ps1') -Config Release
}

if (-not (Test-Path $ExePath)) {
    throw "Could not find built binary at '$ExePath'. Run .\scripts\build.ps1 first or omit -SkipBuild."
}

# 2. Stage clean portable package
Write-Step "Staging portable package in $StageDir"
if (Test-Path $StageRoot) {
    Remove-Item -Recurse -Force $StageRoot
}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
New-Item -ItemType Directory -Force -Path $StageDir | Out-Null

Copy-Item -Path $ExePath -Destination $StageDir -Force
Get-ChildItem -Path $BuildDir -Filter '*.dll' -File -ErrorAction SilentlyContinue | ForEach-Object {
    Copy-Item -Path $_.FullName -Destination $StageDir -Force
}

foreach ($doc in @('EULA.txt', 'README.md')) {
    $docSrc = Join-Path $Root $doc
    if (Test-Path $docSrc) {
        Copy-Item -Path $docSrc -Destination $StageDir -Force
    }
}

foreach ($folder in @('shaders', 'Modules', 'Builtin', 'Presets', 'examples')) {
    $src = Join-Path $BuildDir $folder
    if (-not (Test-Path $src)) {
        $src = Join-Path $Root $folder
    }
    if (Test-Path $src) {
        Copy-Item -Path $src -Destination (Join-Path $StageDir $folder) -Recurse -Force
    }
}

$HowToRun = @"
Fractal $Version (Windows x64 Portable)
=======================================

1. Double-click Fractal.exe to launch.
2. React to your PC's music (Spotify, YouTube, DJ app):
   Top bar -> Audio -> System Audio (Default Output)
3. Load starter presets (backgrounds, fake strobes, lasers, MilkDrop):
   Press Shift+B (Scenes & Presets) -> click anything under Disk Presets.
   (You can also drag & drop any .milk preset file straight onto the window.)
4. Useful shortcuts:
   1..9         Switch scenes       F1..F10     Hot-load quick slots
   [ / ]        Prev / Next scene   Tab         Hide/show UI
   F11          Fullscreen          Shift+I     Audio & Video I/O Manager
   Shift+G      Stage Control Deck  Shift+Backspace  Global Panic Blackout

If Windows says VCRUNTIME140.dll or MSVCP140.dll is missing, install:
https://aka.ms/vs/17/release/vc_redist.x64.exe
"@
Set-Content -Path (Join-Path $StageDir 'HOW_TO_RUN.txt') -Value $HowToRun -Encoding UTF8

# 3. Zip & SHA-256 checksum
Write-Step "Creating $ZipPath"
if (Test-Path $ZipPath) { Remove-Item -Force $ZipPath }
if (Test-Path $ShaPath) { Remove-Item -Force $ShaPath }

Compress-Archive -Path $StageDir -DestinationPath $ZipPath -CompressionLevel Optimal
$Hash = (Get-FileHash -Path $ZipPath -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -Path $ShaPath -Value "$Hash  $PackageName.zip" -Encoding Ascii

Remove-Item -Recurse -Force $StageRoot -ErrorAction SilentlyContinue

$SizeMB = [Math]::Round((Get-Item $ZipPath).Length / 1MB, 2)
Write-Host "    Package : $ZipPath ($SizeMB MB)" -ForegroundColor Green
Write-Host "    SHA-256 : $Hash" -ForegroundColor Green

if ($NoUpload) {
    Write-Host "`nPackage ready (skipped GitHub upload because -NoUpload was set)." -ForegroundColor Yellow
    exit 0
}

# 4. Commit & push latest source changes (unless -NoGitPush)
if (-not $NoGitPush -and (Get-Command 'git' -ErrorAction SilentlyContinue) -and (Test-Path (Join-Path $Root '.git'))) {
    Push-Location $Root
    try {
        $dirty = (& git status --porcelain)
        if ($LASTEXITCODE -eq 0 -and $dirty) {
            Write-Step "Committing latest changes for $Version"
            & git add -A
            if ($LASTEXITCODE -ne 0) { throw 'git add failed' }
            & git commit -m "Release $Version"
            if ($LASTEXITCODE -ne 0) { throw 'git commit failed' }
        }
        Write-Step 'Pushing source commits to GitHub'
        & git push
        if ($LASTEXITCODE -ne 0) { throw 'git push failed (run git push manually or pass -NoGitPush)' }
    } finally {
        Pop-Location
    }
}

# 5. Publish to GitHub Releases via gh CLI (if available and logged in)
$ReleaseNotes = $Notes
if ([string]::IsNullOrWhiteSpace($ReleaseNotes)) {
    $ReleaseNotes = @"
Portable **Windows x64** release of **Fractal** ($Version).

### How to Run (No Build Tools Required)
1. Download ``$PackageName.zip`` below and extract it anywhere.
2. Run ``Fractal.exe``.
3. In the top bar, choose **Audio -> System Audio (Default Output)** to react to any audio playing on Windows.
4. Press **Shift+B** to open **Scenes & Presets** (includes video backgrounds, projector fake-strobes/lasers, MilkDrop ``.milk`` presets, and multi-projector stage rigs).

> If Windows reports a missing ``VCRUNTIME140.dll`` or ``MSVCP140.dll``, install the [Microsoft Visual C++ Redistributable (x64)](https://aka.ms/vs/17/release/vc_redist.x64.exe).

**SHA-256:** ``$Hash``
"@
}

$NotesTmp = Join-Path $OutDir 'release_notes.tmp.md'
Set-Content -Path $NotesTmp -Value $ReleaseNotes -Encoding UTF8

$HasGh = [bool](Get-Command 'gh' -ErrorAction SilentlyContinue)
$GhAuthed = $false
if ($HasGh) {
    $prevPref = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    & gh auth status *> $null
    $GhAuthed = ($LASTEXITCODE -eq 0)
    $ErrorActionPreference = $prevPref
}

if ($HasGh -and $GhAuthed) {
    Push-Location $Root
    try {
        $prevPref = $ErrorActionPreference
        $ErrorActionPreference = 'Continue'
        & gh release view $Version *> $null
        $ReleaseExists = ($LASTEXITCODE -eq 0)
        $ErrorActionPreference = $prevPref

        if ($ReleaseExists) {
            Write-Step "Updating assets on existing GitHub release $Version"
            & gh release upload $Version $ZipPath $ShaPath --clobber
            if ($LASTEXITCODE -ne 0) { throw 'gh release upload failed' }
        } else {
            Write-Step "Creating GitHub release $Version"
            & gh release create $Version $ZipPath $ShaPath --title $Title --notes-file $NotesTmp
            if ($LASTEXITCODE -ne 0) { throw 'gh release create failed' }
        }

        $Url = (& gh release view $Version --json url --jq .url 2>$null)
        if ($Url) {
            Write-Host "`nPublished! Share this link with your friend:" -ForegroundColor Green
            Write-Host "  $Url" -ForegroundColor White
        }
    } finally {
        Pop-Location
        Remove-Item -Force $NotesTmp -ErrorAction SilentlyContinue
    }
} else {
    Remove-Item -Force $NotesTmp -ErrorAction SilentlyContinue
    Write-Step 'GitHub CLI (gh) is not installed or not signed in'
    Write-Host "Your portable ZIP is built and ready here:`n  $ZipPath`n" -ForegroundColor Green
    Write-Host 'Choose either way to publish it on GitHub:' -ForegroundColor Yellow
    Write-Host '  Option A (automatic via PowerShell):'
    Write-Host '    winget install GitHub.cli'
    Write-Host '    gh auth login'
    Write-Host "    .\scripts\release.ps1 -Version $Version -SkipBuild`n"
    Write-Host '  Option B (browser upload):'
    Write-Host '    Open your GitHub repo -> Releases -> "Draft a new release",'
    Write-Host "    create tag $Version, and drag in $PackageName.zip."
    Start-Process explorer.exe -ArgumentList "/select,`"$ZipPath`""
}

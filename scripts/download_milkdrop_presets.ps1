# Download official MilkDrop preset packs from GitHub (projectM-visualizer)
# Usage:
#   .\scripts\download_milkdrop_presets.ps1
#   .\scripts\download_milkdrop_presets.ps1 -IncludeOriginal

param(
    [switch]$IncludeOriginal,
    [switch]$NoSyncBuild
)

$ErrorActionPreference = "Stop"

$Root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$MilkRoot = Join-Path $Root "Presets\MilkDrop"
New-Item -ItemType Directory -Force -Path $MilkRoot | Out-Null

function Install-MilkPack {
    param(
        [string]$PackName,
        [string]$RepoSlug,
        [string]$DestSubdir
    )

    $DestDir = Join-Path $MilkRoot $DestSubdir
    New-Item -ItemType Directory -Force -Path $DestDir | Out-Null

    $TmpDir = Join-Path ([System.IO.Path]::GetTempPath()) ("fractal_milk_" + [System.Guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Force -Path $TmpDir | Out-Null
    $ZipPath = Join-Path $TmpDir "pack.zip"
    $ExtractDir = Join-Path $TmpDir "unzipped"

    $Branches = @("master", "main")
    $Downloaded = $false
    foreach ($br in $Branches) {
        $Url = "https://github.com/$RepoSlug/archive/refs/heads/$br.zip"
        try {
            Write-Host "Downloading $PackName from $Url ..." -ForegroundColor Cyan
            Invoke-WebRequest -Uri $Url -OutFile $ZipPath -UseBasicParsing
            $Downloaded = $true
            break
        } catch {
            Write-Host "Branch '$br' not found, trying next..." -ForegroundColor DarkGray
        }
    }

    if (-not $Downloaded) {
        Remove-Item -Recurse -Force $TmpDir -ErrorAction SilentlyContinue
        throw "Could not download $PackName ($RepoSlug)."
    }

    Write-Host "Extracting .milk files into $DestDir ..." -ForegroundColor Cyan
    Expand-Archive -Path $ZipPath -DestinationPath $ExtractDir -Force

    $MilkFiles = Get-ChildItem -Path $ExtractDir -Recurse -File -Filter "*.milk"
    $Count = 0
    foreach ($f in $MilkFiles) {
        Copy-Item -Path $f.FullName -Destination (Join-Path $DestDir $f.Name) -Force
        $Count++
    }

    Remove-Item -Recurse -Force $TmpDir -ErrorAction SilentlyContinue
    Write-Host "Installed $Count .milk presets into $DestDir" -ForegroundColor Green
    return $Count
}

$Total = 0
$Total += Install-MilkPack -PackName "Cream of the Crop MilkDrop Pack" `
                           -RepoSlug "projectM-visualizer/presets-cream-of-the-crop" `
                           -DestSubdir "CreamOfTheCrop"

if ($IncludeOriginal) {
    $Total += Install-MilkPack -PackName "Original MilkDrop Preset Pack" `
                               -RepoSlug "projectM-visualizer/presets-milkdrop-original" `
                               -DestSubdir "MilkDropOriginal"
}

$BuildPresets = Join-Path $Root "build\Release\Presets\MilkDrop"
if (-not $NoSyncBuild -and (Test-Path (Join-Path $Root "build\Release\Presets"))) {
    Write-Host "Syncing downloaded .milk packs into build\Release\Presets\MilkDrop ..." -ForegroundColor Cyan
    New-Item -ItemType Directory -Force -Path $BuildPresets | Out-Null
    Copy-Item -Path (Join-Path $MilkRoot "*") -Destination $BuildPresets -Recurse -Force
}

Write-Host ""
Write-Host "Done! $Total MilkDrop presets downloaded." -ForegroundColor Green
Write-Host "Point any MilkWarp node's 'Milk Folder' to Presets\MilkDrop\CreamOfTheCrop (or drag & drop any .milk file onto Fractal),"
Write-Host "or open Presets\StylishShowpieces\01_MilkDrop_AutoDJ_Jukebox.fractal and enable Auto Cycle!"

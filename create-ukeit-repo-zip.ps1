# create-ukeit-repo-zip.ps1
# Verifies all required Web, C++17 JUCE, and CI/CD files exist and bundles them cleanly.

$ErrorActionPreference = "Stop"

$requiredFiles = @(
    "index.html",
    "CMakeLists.txt",
    "Source/PluginProcessor.h",
    "Source/PluginProcessor.cpp",
    "Source/PluginEditor.h",
    "Source/PluginEditor.cpp",
    "Source/StrumEngine/UkeItCookIslandsStrummer.h",
    "Source/StrumEngine/UkeItCookIslandsStrummer.cpp",
    ".github/workflows/pages.yml",
    ".github/workflows/build-plugins.yml"
)

$optionalFiles = @(
    "README.md",
    "LICENSE",
    ".nojekyll",
    "Source/StrumEngine/ProcessorWiringExample.cpp",
    "TECHNICAL_DSP_REALTIME_AUDIT.md",
    "UI_UX_PERFORMANCE_AUDIT.md"
)

$missing = @()
foreach ($file in $requiredFiles) {
    if (-not (Test-Path $file)) {
        $missing += $file
    }
}

if ($missing.Count -gt 0) {
    Write-Error ("Cannot build archive. Missing required files:`n - " + ($missing -join "`n - "))
    exit 1
}

$stagingDir = Join-Path $env:TEMP "UkeIt-Repo-Staging"
$outputZip  = Join-Path (Get-Location) "UkeIt-Studio-GitHub-Repo.zip"

if (Test-Path $stagingDir) { Remove-Item $stagingDir -Recurse -Force }
if (Test-Path $outputZip)  { Remove-Item $outputZip -Force }

New-Item -ItemType Directory -Path $stagingDir | Out-Null

$allFiles = $requiredFiles + ($optionalFiles | Where-Object { Test-Path $_ })
foreach ($relPath in $allFiles) {
    $destPath = Join-Path $stagingDir $relPath
    $destDir  = Split-Path $destPath -Parent
    if (-not (Test-Path $destDir)) {
        New-Item -ItemType Directory -Path $destDir -Force | Out-Null
    }
    Copy-Item -Path $relPath -Destination $destPath -Force
}

Compress-Archive -Path (Join-Path $stagingDir "*") -DestinationPath $outputZip -CompressionLevel Optimal
Remove-Item $stagingDir -Recurse -Force

Write-Host "Successfully built: $outputZip ($($allFiles.Count) files bundled)" -ForegroundColor Green

param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$OutputDir = "dist\PrismView"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
. (Join-Path $PSScriptRoot "toolchain.ps1")
Enter-PvToolchain
$WindeployQt = Join-Path $QtBin "windeployqt.exe"

$BuildBin = Join-Path $Root "build\bin"
$AppExeSrc = Join-Path $BuildBin "PrismView.exe"
$CoreDllSrc = Join-Path $BuildBin "pv_core.dll"
$QmlDir = Join-Path $Root "app\qml"
$OutPath = if ([System.IO.Path]::IsPathRooted($OutputDir)) { $OutputDir } else { Join-Path $Root $OutputDir }

if (-not (Test-Path $AppExeSrc)) {
    throw "Missing $AppExeSrc. Build PrismView first with .\build.ps1."
}
if (-not (Test-Path $CoreDllSrc)) {
    throw "Missing $CoreDllSrc. Build PrismView first with .\build.ps1."
}
if (-not (Test-Path $WindeployQt)) {
    throw "Missing windeployqt.exe at $WindeployQt."
}

Write-Host "=== Packaging PrismView ($Config) -> $OutPath ===" -ForegroundColor Cyan
if (Test-Path $OutPath) {
    Remove-Item -Recurse -Force $OutPath
}
New-Item -ItemType Directory -Force -Path $OutPath | Out-Null

Copy-Item $AppExeSrc (Join-Path $OutPath "PrismView.exe") -Force
Copy-Item $CoreDllSrc (Join-Path $OutPath "pv_core.dll") -Force

# File-type icons used by register_file_types.ps1 (DefaultIcon paths point here).
$IconOut = Join-Path $OutPath "icons"
New-Item -ItemType Directory -Force -Path $IconOut | Out-Null
Copy-Item (Join-Path $Root "app\resources\filetypes\*.ico") $IconOut -Force
Copy-Item (Join-Path $Root "app\resources\icons\prismview.ico") $IconOut -Force

$modeFlag = if ($Config -eq "Debug") { "--debug" } else { "--release" }
& $WindeployQt $modeFlag --qmldir $QmlDir --no-translations --no-compiler-runtime (Join-Path $OutPath "PrismView.exe")
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt.exe failed with exit code $LASTEXITCODE"
}

# Bundle the MSVC runtime DLLs so the package runs without the Visual C++ Redistributable.
$crt = Get-ChildItem (Join-Path $env:VCToolsRedistDir "x64") -Directory -Filter "Microsoft.VC*.CRT" | Select-Object -First 1
if (-not $crt) { throw "MSVC runtime DLLs not found under $env:VCToolsRedistDir" }
Copy-Item (Join-Path $crt.FullName "*.dll") $OutPath -Force

$files = Get-ChildItem -Recurse -File $OutPath
$totalMb = [math]::Round((($files | Measure-Object -Property Length -Sum).Sum / 1MB), 2)
Write-Host "=== Package Complete: $($files.Count) files, $totalMb MB at $OutPath ===" -ForegroundColor Green

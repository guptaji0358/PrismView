$ErrorActionPreference = "Continue"
Write-Host "=== PrismView Environment Check ===" -ForegroundColor Cyan

. (Join-Path $PSScriptRoot "toolchain.ps1")
try { Enter-PvToolchain } catch { Write-Host $_.Exception.Message -ForegroundColor Red }

$checks = @(
    @{ Name = "rustc (MSVC)"; Path = $env:RUSTC },
    @{ Name = "cargo (MSVC)"; Path = $Cargo },
    @{ Name = "cmake (Visual Studio)"; Path = $CMakeExe },
    @{ Name = "ninja (Visual Studio)"; Path = $NinjaExe },
    @{ Name = "cl (MSVC)"; Path = (Get-Command cl -ErrorAction SilentlyContinue).Source },
    @{ Name = "Qt MSVC kit"; Path = (Join-Path $QtDir "lib\cmake\Qt6\Qt6Config.cmake") },
    @{ Name = "python"; Path = (Get-Command python -ErrorAction SilentlyContinue).Source },
    @{ Name = "git"; Path = (Get-Command git -ErrorAction SilentlyContinue).Source }
)

foreach ($c in $checks) {
    if ($c.Path -and (Test-Path $c.Path)) {
        Write-Host "[OK]      $($c.Name): $($c.Path)" -ForegroundColor Green
    } else {
        Write-Host "[MISSING] $($c.Name)" -ForegroundColor Red
    }
}

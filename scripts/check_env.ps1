$ErrorActionPreference = "Continue"
Write-Host "=== PrismView Environment Check ===" -ForegroundColor Cyan

$checks = @(
    @{ Name = "rustc"; Path = (Get-Command rustc -ErrorAction SilentlyContinue).Source },
    @{ Name = "cargo"; Path = (Get-Command cargo -ErrorAction SilentlyContinue).Source },
    @{ Name = "cmake (Qt)"; Path = "D:\Library\Qt6\Tools\CMake_64\bin\cmake.exe" },
    @{ Name = "ninja (Qt)"; Path = "D:\Library\Qt6\Tools\Ninja\ninja.exe" },
    @{ Name = "g++ (Qt MinGW 15.1)"; Path = "D:\Library\Qt6\Tools\mingw1510_64\bin\g++.exe" },
    @{ Name = "Qt 6.12.1 mingw_64"; Path = "D:\Library\Qt6\6.12.1\mingw_64\lib\cmake\Qt6\Qt6Config.cmake" },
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

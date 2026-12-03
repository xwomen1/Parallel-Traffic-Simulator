$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { $env:Path += ';C:\Program Files\CMake\bin' }
$toolchain = 'C:/Dev/vcpkg/scripts/buildsystems/vcpkg.cmake'
if (-not (Test-Path $toolchain)) { throw 'vcpkg toolchain not found at C:/Dev/vcpkg' }
cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 "-DCMAKE_TOOLCHAIN_FILE=$toolchain"
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
cmake --build build --config Release
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
Write-Host 'Build successful. Run .\build\Release\traffic.exe' -ForegroundColor Green

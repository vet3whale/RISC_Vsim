# run from any directory; output stays inside this project.
param([string]$OutputDirectory = "build/powershell")
$ErrorActionPreference = "Stop"
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
    $simSources = @(Get-ChildItem .\src\decoder\*.cpp, .\src\simulator\*.cpp | ForEach-Object { $_.FullName })
    $executable = Join-Path $OutputDirectory "RISC-Vsim.exe"
    g++ -std=c++14 -Wall -Wextra -I .\include .\src\main.cpp @simSources -o $executable
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
    python .\tests\check.py $executable
    if ($LASTEXITCODE -ne 0) { throw "tests failed" }
} finally {
    Pop-Location
}

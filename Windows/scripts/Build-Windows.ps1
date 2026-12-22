param([string]$BuildDirectory = (Join-Path $PSScriptRoot '..\build'))
$ErrorActionPreference = 'Stop'
$source = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
cmake -S $source -B $BuildDirectory -A x64
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
cmake --build $BuildDirectory --config Release --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
ctest --test-dir $BuildDirectory -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
Write-Host "Built: $BuildDirectory\AudioChain_artefacts\Release\AudioChain.exe"

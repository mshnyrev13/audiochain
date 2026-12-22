param([string]$Executable = (Join-Path $PSScriptRoot '..\AudioChain.exe'))
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path $Executable).Path
$out = Join-Path ([Environment]::GetFolderPath('Desktop')) ('AudioChain-Diagnostics-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $out | Out-Null
function Invoke-AudioChain([string[]]$Arguments) {
    $quoted = $Arguments | ForEach-Object { '"' + ($_ -replace '"','\"') + '"' }
    $process = Start-Process -FilePath $exe -ArgumentList $quoted -PassThru
    if (-not $process.WaitForExit(60000)) { $process.Kill(); throw 'AudioChain test exceeded 60 seconds' }
    if ($process.ExitCode -ne 0) { throw "AudioChain diagnostic failed: $($process.ExitCode)" }
}
Invoke-AudioChain @('--self-test','--report-output',(Join-Path $out 'self-test.json'))
Invoke-AudioChain @('--device-report','--report-output',(Join-Path $out 'devices.json'))
Invoke-AudioChain @('--ui-smoke','--report-output',(Join-Path $out 'ui.json'))
$identity = @{ windows = [Environment]::OSVersion.VersionString; architecture = $env:PROCESSOR_ARCHITECTURE; executableSHA256 = (Get-FileHash $exe -Algorithm SHA256).Hash; remoteSession = ($null -ne $env:SESSIONNAME -and $env:SESSIONNAME.StartsWith('RDP-')); hardwareAudioTested = $false }
$identity | ConvertTo-Json | Set-Content -Encoding utf8 (Join-Path $out 'environment.json')
Write-Host "Diagnostics saved: $out"
Write-Host 'No audio device was opened. Listening, virtual-cable routing and vendor VST3 testing are separate checks.'

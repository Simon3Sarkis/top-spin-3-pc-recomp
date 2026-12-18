# Copy the built game (exe, DLLs, config) to work\bin\<Name> for long test runs:
#   & .\tools\copy_build.ps1 -Name proof1   then run_script.ps1 ... -Bin <that folder>
param([Parameter(Mandatory = $true)][string]$Name)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$src = Join-Path $root 'out\build\win-amd64-relwithdebinfo'
$dst = Join-Path $root "work\bin\$Name"
New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item (Join-Path $src 'topspin3.exe'), (Join-Path $src 'topspin3.pdb') $dst -Force
Get-ChildItem (Join-Path $root 'third_party\rexglue-sdk\out\win-amd64') -Filter *.dll | Copy-Item -Destination $dst -Force
Copy-Item (Join-Path $root 'config\topspin3.runtime.toml') (Join-Path $dst 'topspin3.toml') -Force
if (-not (Test-Path (Join-Path $dst 'game'))) { cmd /c mklink /J "$(Join-Path $dst 'game')" "$(Join-Path $root 'game')" | Out-Null }
$dst

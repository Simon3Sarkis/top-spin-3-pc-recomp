# Imitates RecompLauncher starting the release (no launcher needed): unpacks the dist zip into a fresh
# {install}, writes topspin3.user.toml as Easy Setup does (the copy in game_data_root, a setting or two),
# starts topspin3.exe with packaging/recomplauncher.json's start.args and the launcher's variables
# (RECOMPLAUNCHER=1, _VERSION, _MODE, _PAD, _DATA = {install}\recompdata), lets it boot for -Seconds,
# stops it (by its process id), then lists what was written: under {data}, under {install}, and
# anything new elsewhere (Documents\topspin3, %APPDATA%, %LOCALAPPDATA%, the temp folder).
#   & .\tools\launcher_test.ps1 -Name rl1 [-Zip dist\topspin3-v0.1.0-windows-x64.zip] [-Game <iso or folder>]
param([Parameter(Mandatory = $true)][string]$Name, [string]$Zip = '', [string]$Game = '',
      [int]$Seconds = 75, [string]$Mode = 'desktop', [string]$Pad = 'xbox')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not $Zip) { $Zip = (Get-ChildItem (Join-Path $root 'dist') -Filter 'topspin3-v*-windows-x64.zip' | Sort-Object LastWriteTime | Select-Object -Last 1).FullName }
if (-not $Game) { $Game = (Resolve-Path (Join-Path $root '..\Top Spin 3 (USA, Europe) (En,Fr,De,Es,It).iso')).Path }
$base = Join-Path $root "work\rltest\$Name"
if (Test-Path $base) { throw "$base exists: pick a new name" }
$install = Join-Path $base 'install'
$data = Join-Path $install 'recompdata'
New-Item -ItemType Directory -Force $install | Out-Null
Expand-Archive -Path $Zip -DestinationPath $install
$manifest = Get-Content (Join-Path $install 'recomplauncher.json') -Raw | ConvertFrom-Json
$shipped = @(Get-ChildItem $install -Recurse -File | ForEach-Object { $_.FullName })
$gameTime = (Get-Item $Game).LastWriteTime

# Easy Setup: config.game_path gets the copy; settings rows write their keys (TOML strings quoted).
$game_toml = $Game.Replace('\', '\\')
@"
game_data_root = "$game_toml"
fullscreen = false
aspect_ratio = "16:9"
"@ | Set-Content -Encoding utf8 (Join-Path $install 'topspin3.user.toml')

$env:RECOMPLAUNCHER = '1'
$env:RECOMPLAUNCHER_VERSION = '0.0.0-imitation'
$env:RECOMPLAUNCHER_MODE = $Mode
$env:RECOMPLAUNCHER_PAD = $Pad
$env:RECOMPLAUNCHER_DATA = $data
$watch = @((Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'topspin3'), $env:APPDATA, $env:LOCALAPPDATA, $env:TEMP)
$start = Get-Date
$exe = Join-Path $install ($manifest.start.program[0])
$proc = Start-Process $exe -WorkingDirectory $install -ArgumentList $manifest.start.args -PassThru
"started pid $($proc.Id): $exe $($manifest.start.args -join ' ')"
$exited = $proc.WaitForExit($Seconds * 1000)
if ($exited) { "exited by itself after $([int]((Get-Date) - $start).TotalSeconds)s, code $($proc.ExitCode)" }
else { Stop-Process -Id $proc.Id -Force; $proc.WaitForExit(10000) | Out-Null; "stopped pid $($proc.Id) after ${Seconds}s" }
foreach ($v in 'RECOMPLAUNCHER', 'RECOMPLAUNCHER_VERSION', 'RECOMPLAUNCHER_MODE', 'RECOMPLAUNCHER_PAD', 'RECOMPLAUNCHER_DATA') {
  Remove-Item "env:$v"
}

function Show($title, $files) {
  "== $title ($(@($files).Count) files)"
  $files | ForEach-Object { "  {0,10:N0}  {1}" -f $_.Length, $_.FullName.Substring($base.Length + 1) }
}
$inData = @(Get-ChildItem $data -Recurse -File -ErrorAction SilentlyContinue)
$inInstall = @(Get-ChildItem $install -Recurse -File | Where-Object { $_.FullName -notlike "$data\*" -and $shipped -notcontains $_.FullName })
$cacheFiles = @($inData | Where-Object { $_.FullName -like "$data\cache\*" })
Show '{data} (RECOMPLAUNCHER_DATA), cache' $cacheFiles
Show '{data}, the rest' @($inData | Where-Object { $_.FullName -notlike "$data\cache\*" })
Show '{install}, new files' $inInstall
"== elsewhere: new or changed since the start, names with topspin3 / 545407FF / rexglue"
$other = foreach ($w in $watch) {
  if (Test-Path $w) {
    Get-ChildItem $w -Recurse -Depth 3 -Force -ErrorAction SilentlyContinue |
      Where-Object { $_.LastWriteTime -ge $start -and $_.FullName -match 'topspin|545407FF|rexglue|xenos' }
  }
}
if ($other) { $other | ForEach-Object { "  $($_.FullName)" } } else { "  none" }
"== the copy (read only): last written $((Get-Item $Game).LastWriteTime) (before: $gameTime)"
"== saves paths in the manifest, as they stand now:"
foreach ($s in $manifest.saves) {
  $p = $s.Replace('{data}', $data).Replace('{install}', $install).Replace('/', '\')
  "  {0,-6} {1}" -f $(if (Test-Path $p) { 'there' } else { 'not' }), $s
}
$log = Get-ChildItem (Join-Path $install 'logs') -Filter *.log -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1
if ($log) {
  "== log $($log.Name):"
  Select-String -Path $log.FullName -Pattern 'RecompLauncher:|Setup: game|User data|Cache|ts3: shader|fullscreen|Input: now|frame stats' |
    Select-Object -First 14 | ForEach-Object { "  $($_.Line.Trim())" }
}

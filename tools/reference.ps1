# Runs tests/channels/run.txt and compares the channel values with tests/channels/expected.txt.
# Usage: powershell -ExecutionPolicy Bypass -File tools\reference.ps1 [-Update]
#   -Update   records the values of this run as the reference
param([switch]$Update, [string]$Exe = 'bin\Release\evisto.exe')

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dir = Join-Path $root 'tests\channels'
$exePath = Join-Path $root $Exe
$out = Join-Path $env:TEMP 'evisto-channels.txt'
$script = Join-Path $env:TEMP 'evisto-channels-run.txt'
if (Test-Path $out) { Remove-Item $out }

$text = (Get-Content (Join-Path $dir 'run.txt') -Raw).Replace('{dir}', $dir.Replace('\', '/')).Replace('{out}', $out.Replace('\', '/'))
[IO.File]::WriteAllText($script, $text)
$process = Start-Process $exePath -ArgumentList '--script', "`"$script`"" -PassThru
if (-not $process.WaitForExit(120000)) { $process.Kill(); throw 'Evisto did not quit' }
if (-not (Test-Path $out)) { throw 'No channel values written' }

$expected = Join-Path $dir 'expected.txt'
if ($Update) { Copy-Item $out $expected -Force; Write-Host "Reference recorded: $expected"; return }
$diff = Compare-Object (Get-Content $expected) (Get-Content $out) -SyncWindow 3
if ($diff) { $diff | Format-Table -AutoSize | Out-String | Write-Host; throw 'Channel values differ from the reference' }
Write-Host 'Channel values match the reference'

# Fast gameplay checks, plus an optional native Vulkan launch through the bridge.
param(
    [switch]$Vulkan,
    [string]$Exe,
    [string]$Python = 'python'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$tests = Join-Path $root 'tests\wildlands_smoke.py'
& $Python -B $tests
if ($LASTEXITCODE -ne 0) { throw 'Wildlands Python checks failed.' }
if (-not $Vulkan) { return }

$scenario = Join-Path ([IO.Path]::GetTempPath()) ('wildlands-smoke-'+[guid]::NewGuid().ToString('N')+'.txt')
@'
open {project}
wait 12
scripts allow
present
wait 15
goto 1
wait 35
key p
wait 5
key n
wait 5
key f
wait 5
key f
wait 5
key enter
wait 25
shot {out}/journal.png
save
wait 8
'@ | Set-Content -LiteralPath $scenario -Encoding ascii
try {
    $argsNative = @{Script=$scenario; Presentation=(Join-Path $root 'samples\wildlands'); PassThru=$true}
    if ($Exe) { $argsNative.Exe = $Exe }
    $run = & (Join-Path $PSScriptRoot 'bridge.ps1') @argsNative
    $shot = Join-Path $run.Directory 'journal.png'
    if (-not (Test-Path -LiteralPath $shot)) { throw "Vulkan screenshot missing. Run: $($run.Directory)" }
    if (-not (Select-String -LiteralPath $run.Log -SimpleMatch 'Script slide' -Quiet)) {
        throw "The Wildlands widget did not load. Run: $($run.Directory)"
    }
    & $Python -B $tests $run.Project
    if ($LASTEXITCODE -ne 0) { throw "Vulkan scenario save did not match expectations. Run: $($run.Directory)" }
    "Wildlands Vulkan: $shot"
} finally {
    Remove-Item -LiteralPath $scenario
}

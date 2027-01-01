# Run a bridge script against a disposable portable Evisto and a copy of the input.
# Use open {project} and shot {out}/name.png (the shot command takes a raw path).
# Same behaviour as tools/bridge.py, whose header holds the manual of the script commands (all of them:
# docs/BRIDGE.ai.md). Example:  .\tools\bridge.ps1 -Script game.txt -Presentation samples\python-examples
# Failures (unknown command, failed expect or waitfor, -Reference differences) raise a short summary.
param(
    [Parameter(Mandatory)][string]$Script,
    [Parameter(Mandatory)][string]$Presentation,
    [string]$Exe,
    [ValidateSet('vulkan','opengl')][string]$Renderer = 'vulkan',
    [ValidateRange(640,3840)][int]$Width = 1600,
    [ValidateRange(480,2160)][int]$Height = 900,
    [ValidateRange(5,600)][int]$Timeout = 90,
    # Folder of reference screenshots: each PNG must match the shot of the same name
    [string]$Reference,
    [switch]$PassThru
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $Exe) { $Exe = Join-Path $root 'bin\Release\evisto.exe' }
$exePath = (Get-Item -LiteralPath $Exe).FullName
$source = Get-Item -LiteralPath $Presentation
if (-not $source.PSIsContainer -and $source.Name -eq 'presentation.json') {
    $source = $source.Directory
}
if ($source.PSIsContainer) {
    if (-not (Test-Path -LiteralPath (Join-Path $source.FullName 'presentation.json') -PathType Leaf)) {
        throw "No presentation.json in $($source.FullName)"
    }
} elseif ($source.Extension -ne '.evo') {
    throw 'Select an .evo archive, a presentation.json file, or its folder.'
}
$lines = Get-Content -Raw -LiteralPath $Script -Encoding UTF8
if (-not $lines.Contains('{project}')) { throw 'The bridge script must open the {project} copy.' }
$run = Join-Path ([IO.Path]::GetTempPath()) ('evisto-bridge-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
$resources = Split-Path -Parent $exePath
$portableExe = Join-Path $run 'evisto.exe'
Copy-Item -LiteralPath $exePath -Destination $portableExe
foreach ($dir in 'fonts','lang','icons','dict') {
    $from = Join-Path $resources $dir
    if (Test-Path -LiteralPath $from -PathType Container) {
        Copy-Item -LiteralPath $from -Destination $run -Recurse
    }
}
Get-ChildItem -LiteralPath $resources -Filter '*.dll' -File | Copy-Item -Destination $run
New-Item -ItemType File -Path (Join-Path $run 'portable') | Out-Null
$clipboard = Join-Path $run 'clipboard.txt'
New-Item -ItemType File -Path $clipboard | Out-Null

$copy = Join-Path $run $(if ($source.PSIsContainer) {'presentation'} else {$source.Name})
Copy-Item -LiteralPath $source.FullName -Destination $copy -Recurse
$project = if ($source.PSIsContainer) { Join-Path $copy 'presentation.json' } else {$copy}
$lines = $lines.Replace('{project}',('"'+$project.Replace('\','/')+'"')).Replace('{out}',$run.Replace('\','/'))
$commands = Join-Path $run 'run.txt'
$newLine = [Environment]::NewLine
$header = @('welcome done',('clipboard "'+$clipboard.Replace('\','/')+'"'),'connections deny')
[IO.File]::WriteAllText($commands,((($header+@($lines,'quit')) -join $newLine)+$newLine),[Text.UTF8Encoding]::new($false))
$stdout = Join-Path $run 'stdout.txt'
$stderr = Join-Path $run 'stderr.txt'
$argv = @('--renderer',$Renderer,'--width',$Width,'--height',$Height,'--script',('"'+$commands+'"'))
$process = Start-Process -FilePath $portableExe -ArgumentList $argv -WorkingDirectory $run -PassThru -WindowStyle Hidden -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$null = $process.Handle    # without it PowerShell 5.1 leaves ExitCode empty
if (-not $process.WaitForExit($Timeout*1000)) {
    Stop-Process -Id $process.Id -Force
    throw "Bridge timed out after $Timeout s. Run: $run"
}
$log = Join-Path $run 'data\log.txt'
if ($process.ExitCode -ne 0) { throw "Evisto exited with code $($process.ExitCode). Run: $run" }
# Short summary of the failures, with the line numbers of the script given (the header is not part of it)
$failures = @(Select-String -LiteralPath $stdout -Pattern '^line (\d+): (.*)$' | ForEach-Object {
    $found = $_.Matches[0].Groups
    "line $([int]$found[1].Value - $header.Count): $($found[2].Value)"
})
if ($Reference) {
    Add-Type -AssemblyName System.Drawing
    # Decoded pixels, so that two encodings of the same picture are equal
    # The graphics card may round a few pixels differently from one run to the next
    function Test-Close([byte[]]$a, [byte[]]$b) {
        if ($a.Length -ne $b.Length) { return $false }
        if ([Linq.Enumerable]::SequenceEqual($a, $b)) { return $true }
        for ($i = 0; $i -lt $a.Length; $i++) {
            if ($a[$i] -ne $b[$i] -and [Math]::Abs($a[$i] - $b[$i]) -gt 2) { return $false }
        }
        return $true
    }
    function Get-Pixels([string]$path) {
        $image = [Drawing.Bitmap]::new($path)
        try {
            $area = [Drawing.Rectangle]::new(0, 0, $image.Width, $image.Height)
            $data = $image.LockBits($area, 'ReadOnly', 'Format32bppArgb')
            $bytes = [byte[]]::new($data.Stride * $data.Height)
            [Runtime.InteropServices.Marshal]::Copy($data.Scan0, $bytes, 0, $bytes.Length)
            $image.UnlockBits($data)
            [pscustomobject]@{ Width = $image.Width; Bytes = $bytes }
        } finally { $image.Dispose() }
    }
    $expected = @(Get-ChildItem -LiteralPath $Reference -Filter '*.png' -File)
    if (-not $expected) { throw "No PNG in $Reference" }
    foreach ($file in $expected) {
        $shot = Join-Path $run $file.Name
        if (-not (Test-Path -LiteralPath $shot)) { $failures += "missing shot: $($file.Name)"; continue }
        $a = Get-Pixels $file.FullName
        $b = Get-Pixels $shot
        if ($a.Width -ne $b.Width -or -not (Test-Close $a.Bytes $b.Bytes)) {
            $failures += "different shot: $($file.Name)"
        }
    }
}
if ($failures) { throw "$($failures -join [Environment]::NewLine)$newLine Run: $run" }
if ($PassThru) {
    [pscustomobject]@{ Directory=$run; Project=$project; Log=$log; StdOut=$stdout; StdErr=$stderr }
} else {
    "Bridge completed ($Renderer). Run: $run"
}

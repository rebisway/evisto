# Speed of the drawing, OpenGL against Vulkan: the camera flies over the slides of a presentation while the frames are timed,
# without waiting for the vertical blank. Usage: .\tools\benchmark.ps1 [-Presentation samples\welcome] [-Frames 1200] [-Runs 3]
param(
	[string]$Presentation = "samples\welcome",
	[int]$Frames = 1200,
	[int]$Runs = 3,
	[string]$Exe = "bin\Release\evisto.exe"
)
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root $Exe
$presentation = (Resolve-Path (Join-Path $root (Join-Path $Presentation "presentation.json"))).Path -replace '\\', '/'
$script = Join-Path ([IO.Path]::GetTempPath()) "evisto-benchmark.txt"
# one action per frame: the waits leave the frames to the measure
@("open $presentation", "wait 30", "benchmark $Frames", "wait $($Frames + 200)", "quit") | Set-Content -Path $script -Encoding ascii

foreach ($api in "opengl", "vulkan") {
	for ($run = 1; $run -le $Runs; $run++) {
		$line = & $exe --renderer $api --script $script | Where-Object { $_ -like "benchmark*" } | Select-Object -First 1
		if ($line) { "[$run/$Runs] $line" } else { "[$run/$Runs] $api : no result (does it start?)" }
	}
}
Remove-Item $script -ErrorAction SilentlyContinue

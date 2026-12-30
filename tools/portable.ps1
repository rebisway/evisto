# Portable Evisto for a USB key: a folder, and a zip of it, that run from anywhere without installing anything.
# Usage: powershell -ExecutionPolicy Bypass -File tools\portable.ps1 [-SkipBuild] [-PythonZip FILE] [-NoPython] [-Grammar]
#   -Grammar     the edition with the grammar engine (64 MB more); the default edition checks the spelling only
#   -SkipBuild   use the Release build already in bin\Release
#   -PythonZip   the "embeddable package" of Python 3.12 or later (python-3.x.y-embed-amd64.zip from python.org); when it is not
#                given, the one of the Python installed on this computer (else 3.12.7) is downloaded
#   -NoPython    without Python: the scripts then need one installed on the computer that runs it
# Output: dist\Evisto-<version>[-grammar]-portable\ and dist\Evisto-<version>[-grammar]-portable-win64.zip; the version is read from src\common\version.h.
#
# The `portable` file beside evisto.exe is what makes it portable: the preferences, the history, the libraries of the user and the
# temporary files are kept in the `data` folder beside it, and nothing is written in the profile of the user, in the temporary
# folder of the system or in the registry. The `python` folder beside evisto.exe is the Python the scripts use.
param([switch]$SkipBuild, [string]$PythonZip = '', [switch]$NoPython, [switch]$Grammar)
$dirs = @('dict', 'fonts', 'icons', 'lang') + $(if ($Grammar) { 'grammar-engine' } else { @() })

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$match = Select-String -Path 'src\common\version.h' -Pattern '#define EVISTO_VERSION "([^"]+)"'
if (-not $match) { throw 'EVISTO_VERSION not found in src\common\version.h' }
$version = $match.Matches[0].Groups[1].Value
Write-Host "== Evisto $version, portable"

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw 'Visual Studio not found (vswhere.exe)' }

# The Visual C++ runtime goes beside the executable: the computer that runs it may not have it
$runtime = & $vswhere -all -prerelease -sort -find 'VC\Redist\MSVC\**\x64\Microsoft.VC*.CRT\msvcp140.dll' |
	Where-Object { $_ -notmatch '\\(onecore|debug_nonredist)\\' } | Select-Object -First 1 | Split-Path
if (-not $runtime) { throw 'Visual C++ runtime not found (VC\Redist)' }

if (-not $SkipBuild) {
	$msbuild = & $vswhere -all -prerelease -sort -find 'MSBuild\**\Bin\MSBuild.exe' | Where-Object { $_ -notmatch '\\arm64\\|\\amd64\\' } | Select-Object -First 1
	if (-not $msbuild) { throw 'MSBuild not found' }
	Write-Host '== Build (Release x64)'
	& $msbuild evisto.sln /p:Configuration=Release /p:Platform=x64 /m /v:m /nologo
	if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }
}

$bin = 'bin\Release'
foreach ($item in @('evisto.exe') + $dirs) {
	if (-not (Test-Path "$bin\$item")) { throw "$bin\$item is missing" }
}

# the folder
New-Item -ItemType Directory -Force dist | Out-Null
$name = "Evisto-$version$(if ($Grammar) { '-grammar' })-portable"
$stage = "dist\$name"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item "$bin\evisto.exe", 'LICENSE' $stage
Copy-Item 'third\tsf\LICENSE' "$stage\LICENSE-TinySoundFont.txt"
Copy-Item 'third\miniaudio\LICENSE' "$stage\LICENSE-miniaudio.txt"
Copy-Item 'third\JoltPhysics\LICENSE' "$stage\LICENSE-JoltPhysics.txt"
Copy-Item 'third\glslang\LICENSE.txt' "$stage\LICENSE-glslang.txt"
foreach ($file in 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') { Copy-Item "$runtime\$file" $stage }
foreach ($dir in $dirs) { Copy-Item -Recurse "$bin\$dir" "$stage\$dir" }
foreach ($dir in 'samples', 'templates', 'objects', 'applications') { Copy-Item -Recurse $dir "$stage\$dir" }	# from the sources: a build folder may hold edited copies
Get-ChildItem -Recurse -Directory -Filter '__pycache__' $stage | Remove-Item -Recurse -Force

# Python: the embeddable package, which holds its own standard library and needs no installation
if (-not $NoPython) {
	if (-not $PythonZip) {
		$installed = & python -c "import sys; print('%d.%d.%d' % sys.version_info[:3])" 2>$null
		if (-not $installed -or [version]$installed -lt [version]'3.12') { $installed = '3.12.7' }
		$PythonZip = Join-Path $env:TEMP "python-$installed-embed-amd64.zip"
		if (-not (Test-Path $PythonZip)) {
			Write-Host "== Downloading Python $installed (embeddable package)"
			Invoke-WebRequest "https://www.python.org/ftp/python/$installed/python-$installed-embed-amd64.zip" -OutFile $PythonZip
		}
	}
	if (-not (Test-Path $PythonZip)) { throw "$PythonZip not found" }
	Write-Host '== Python'
	Expand-Archive -Path $PythonZip -DestinationPath "$stage\python"
	if (-not (Test-Path "$stage\python\python3.dll")) { throw 'python3.dll is not in the Python package: use python-3.x.y-embed-amd64.zip' }
	# the licence of Python goes along with it
	if (-not (Test-Path "$stage\python\LICENSE.txt")) { Write-Warning 'LICENSE.txt is missing from the Python package' }
}

# what makes it portable, and the folder that will hold the data of the user
New-Item -ItemType File "$stage\portable" | Out-Null
New-Item -ItemType Directory "$stage\data" | Out-Null
Set-Content -Path "$stage\data\README.txt" -Encoding ASCII -Value 'Evisto keeps its preferences, history and personal libraries here when it runs from this folder.'

# the zip
$zip = "dist\$name-win64.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal

Get-ChildItem dist | Where-Object { $_.Name -like "$name*" } | ForEach-Object {
	if ($_.PSIsContainer) { '{0}  (folder)' -f $_.Name } else { '{0}  {1:N1} MB' -f $_.Name, ($_.Length / 1MB) }
}

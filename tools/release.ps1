# Release of Evisto for Windows: Release build of the Visual Studio solution, installer (Inno Setup) and portable zip.
# Usage: powershell -ExecutionPolicy Bypass -File tools\release.ps1 [-SkipBuild] [-Grammar]
#   -Grammar   the edition with the grammar engine (64 MB more); the default edition checks the spelling only
# Output: dist\Evisto-<version>[-grammar]-setup.exe and dist\Evisto-<version>[-grammar]-win64.zip; the version is read from src\common\version.h.
param([switch]$SkipBuild, [switch]$Grammar)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$match = Select-String -Path 'src\common\version.h' -Pattern '#define EVISTO_VERSION "([^"]+)"'
if (-not $match) { throw 'EVISTO_VERSION not found in src\common\version.h' }
$version = $match.Matches[0].Groups[1].Value
Write-Host "== Evisto $version"

# the libraries: submodules in third\, else the sibling folders
$libs = @('imgui-app', 'imgui-widgets') + $(if ($Grammar) { 'grammar-engine' } else { @() })
$dirs = @('dict', 'fonts', 'icons', 'lang') + $(if ($Grammar) { 'grammar-engine' } else { @() })
$edition = if ($Grammar) { '-grammar' } else { '' }
foreach ($lib in $libs) {
	if (-not (Test-Path "third\$lib\README.md") -and -not (Test-Path "..\$lib\README.md")) {
		throw "$lib is missing: run git submodule update --init"
	}
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw 'Visual Studio not found (vswhere.exe)' }

# The Visual C++ runtime goes beside the executable: a new Windows does not have it
$runtime = & $vswhere -all -prerelease -sort -find 'VC\Redist\MSVC\**\x64\Microsoft.VC*.CRT\msvcp140.dll' |
	Where-Object { $_ -notmatch '\\(onecore|debug_nonredist)\\' } | Select-Object -First 1 | Split-Path
if (-not $runtime) { throw 'Visual C++ runtime not found (VC\Redist)' }
$runtimeFiles = 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll'

if (-not $SkipBuild) {
	# -latest may return nothing while an installation is being updated: take every installation, the most recent first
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
New-Item -ItemType Directory -Force dist | Out-Null

# Installer
$iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") |
	Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'Inno Setup 6 not found (ISCC.exe)' }
Write-Host '== Installer'
$options = @('/Q', "/DAppVersion=$version", "/DRuntimeDir=$runtime") + $(if ($Grammar) { '/DWithGrammar' } else { @() })
& $iscc @options installer\evisto.iss
if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed ($LASTEXITCODE)" }

# Portable zip: the files of the installer, in a folder Evisto-<version>; the data folder (preferences, log) is created at run time
Write-Host '== Zip'
$name = "Evisto-$version$edition"
$stage = Join-Path $env:TEMP "evisto-release\$name"
if (Test-Path (Split-Path $stage)) { Remove-Item -Recurse -Force (Split-Path $stage) }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item "$bin\evisto.exe", 'LICENSE' $stage
Copy-Item 'third\tsf\LICENSE' "$stage\LICENSE-TinySoundFont.txt"
Copy-Item 'third\miniaudio\LICENSE' "$stage\LICENSE-miniaudio.txt"
Copy-Item 'third\JoltPhysics\LICENSE' "$stage\LICENSE-JoltPhysics.txt"
Copy-Item 'third\glslang\LICENSE.txt' "$stage\LICENSE-glslang.txt"
$runtimeFiles | ForEach-Object { Copy-Item "$runtime\$_" $stage }
foreach ($dir in $dirs) {
	Copy-Item -Recurse "$bin\$dir" "$stage\$dir"
}
Copy-Item -Recurse 'samples' "$stage\samples"						# from the sources: a build folder may hold edited copies
Copy-Item -Recurse 'templates' "$stage\templates"
Copy-Item -Recurse 'objects' "$stage\objects"
Get-ChildItem -Recurse -Directory -Filter '__pycache__' $stage | Remove-Item -Recurse -Force
$zip = "dist\$name-win64.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal
Remove-Item -Recurse -Force (Split-Path $stage)

Get-ChildItem dist | Where-Object { $_.Name -like "$name*" } | ForEach-Object { '{0}  {1:N1} MB' -f $_.Name, ($_.Length / 1MB) }

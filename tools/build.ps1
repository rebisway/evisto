# Build the Windows solution. The full log stays in the temp folder.
# Use release.ps1 to create an installer or a portable archive.
param(
    [switch]$SkipBuild,
    [switch]$Grammar,
    [ValidateSet('Release','Debug')][string]$Configuration = 'Release',
    [ValidateRange(0,128)][int]$Jobs = 0,
    [switch]$Detailed
)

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

if (-not (Test-Path 'third\JoltPhysics\Jolt\Jolt.h')) { throw 'JoltPhysics is missing: run git submodule update --init' }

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
	$log = Join-Path ([IO.Path]::GetTempPath()) ("evisto-build-$Configuration-"+[guid]::NewGuid().ToString('N')+'.log')
	$parallel = if ($Jobs) { "/m:$Jobs" } else { '/m' }
	$display = if ($Detailed) { '/v:m' } else { '/noconsolelogger' }
	$watch = [Diagnostics.Stopwatch]::StartNew()
	Write-Host "== Build ($Configuration x64); log: $log"
	& $msbuild evisto.sln "/p:Configuration=$Configuration" /p:Platform=x64 $parallel $display /nologo "/flp:logfile=$log;verbosity=normal;encoding=UTF-8"
	$code = $LASTEXITCODE
	if ($code -ne 0) {
		if (Test-Path -LiteralPath $log) {
			$errors = Select-String -LiteralPath $log -Pattern '\berror\b' | Select-Object -First 8
			if ($errors) { $errors | ForEach-Object { $_.Line.Trim() } }
			else { Get-Content -LiteralPath $log -Tail 8 }
		}
		throw "Build failed ($code); log: $log"
	}
	Write-Host ("Build passed in {0:n1}s." -f $watch.Elapsed.TotalSeconds)
}

$bin = "bin\$Configuration"
foreach ($item in @('evisto.exe') + $dirs) {
	if (-not (Test-Path "$bin\$item")) { throw "$bin\$item is missing" }
}
New-Item -ItemType Directory -Force dist | Out-Null


# Packages of the Evisto modules, signed, for the releases of evisto-modules.
# Usage: powershell -ExecutionPolicy Bypass -File tools\module.ps1 -NewKey -Key <file>     once: the private key, to keep outside the repositories
#        powershell -ExecutionPolicy Bypass -File tools\module.ps1 -Key <file> [-Module sqlite]     after a Release build
# -NewKey writes the public key into src\devices\module_key.h: Evisto has to be built again.
param([Parameter(Mandatory)][string]$Key, [switch]$NewKey, [string]$Module = 'sqlite', [string]$Build = 'bin\Release')

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
Add-Type -AssemblyName System.Security
$blob = [System.Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob

if ($NewKey) {
	if (Test-Path $Key) { throw "$Key exists already: a new key would refuse the packages signed with it" }
	$options = New-Object System.Security.Cryptography.CngKeyCreationParameters
	$options.ExportPolicy = [System.Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
	$pair = [System.Security.Cryptography.CngKey]::Create([System.Security.Cryptography.CngAlgorithm]::ECDsaP256, [NullString]::Value, $options)
	[IO.File]::WriteAllText($Key, [Convert]::ToBase64String($pair.Export($blob)))
	$public = -join ($pair.Export([System.Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob) | ForEach-Object { $_.ToString('x2') })
	$header = 'src\devices\module_key.h'
	$text = [IO.File]::ReadAllText("$root\$header") -replace 'module_public_key = "[0-9a-f]*"', "module_public_key = `"$public`""
	[IO.File]::WriteAllText("$root\$header", $text)
	Write-Host "Private key: $Key (keep it safe, never commit it). Public key written in $header."
	return
}

$pair = [System.Security.Cryptography.CngKey]::Import([Convert]::FromBase64String([IO.File]::ReadAllText($Key)), $blob)
$program = "$Build\connectors\evisto-db-$Module.exe"
if (-not (Test-Path $program)) { throw "$program is missing: build the Release solution first" }
$stage = Join-Path $env:TEMP "evisto-module-$Module"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage, 'dist\modules' | Out-Null
Copy-Item $program, "modules\$Module\module.json", 'LICENSE' $stage
$manifest = Get-Content "$stage\module.json" -Raw | ConvertFrom-Json
if ($manifest.example) { Copy-Item -Recurse "modules\$Module\example" (Join-Path $stage $manifest.example) }
# other files of the module (libraries, notices), relative to the installation of its database system
if (Test-Path "modules\$Module\files.txt") {
	$from = if ($env:PostgreSQLDir) { $env:PostgreSQLDir } else { 'C:\Program Files\PostgreSQL\18' }
	Get-Content "modules\$Module\files.txt" | Where-Object { $_ } | ForEach-Object { Copy-Item (Join-Path $from $_) $stage }
	Copy-Item "modules\$Module\NOTICE.txt" $stage
}
$zip = "dist\modules\evisto-module-$Module-win64.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Add-Type -AssemblyName System.IO.Compression.FileSystem
# entries with "/" names: Compress-Archive of this PowerShell writes "\"
$archive = [IO.Compression.ZipFile]::Open("$root\$zip", 'Create')
Get-ChildItem -Recurse -File $stage | ForEach-Object {
	$name = $_.FullName.Substring($stage.Length + 1).Replace('\', '/')
	[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $_.FullName, $name) | Out-Null
}
$archive.Dispose()
Remove-Item -Recurse -Force $stage
$signer = New-Object System.Security.Cryptography.ECDsaCng($pair)
$signer.HashAlgorithm = [System.Security.Cryptography.CngAlgorithm]::Sha256
[IO.File]::WriteAllBytes("$root\$zip.sig", $signer.SignData([IO.File]::ReadAllBytes("$root\$zip")))
Write-Host "$zip and $zip.sig"
$tag = "$Module-$($manifest.version)"
Write-Host "Attach both to the release $tag of evisto-modules, and give modules.txt at its root this line:"
Write-Host "$Module $($manifest.version) $($manifest.protocol) win64 releases/download/$tag/evisto-module-$Module-win64.zip"

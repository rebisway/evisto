# Bounded, read-only views of the Evisto checkout.
param(
    [Parameter(Mandatory, Position=0)]
    [ValidateSet('map','find','read','changes','diff','today')]
    [string]$Command,
    [Parameter(Position=1)][string]$Value,
    [string]$Scope = '.',
    [ValidateRange(1,2147483647)][int]$Start = 1,
    [ValidateRange(1,500)][int]$Limit = 24,
    [ValidateRange(40,1000)][int]$Width = 180,
    [switch]$Regex,
    [switch]$Staged
)

$ErrorActionPreference = 'Stop'
$root = (Get-Item -LiteralPath (Split-Path -Parent $PSScriptRoot)).FullName
$prefix = $root + [IO.Path]::DirectorySeparatorChar

function Resolve-Scope([string]$Path) {
    if (-not $Path) { return $root }
    if (-not [IO.Path]::IsPathRooted($Path)) { $Path = Join-Path $root $Path }
    $resolved = [IO.Path]::GetFullPath($Path)
    if ($resolved -ne $root -and -not $resolved.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase)) {
        throw "Path is outside the Evisto checkout: $Path"
    }
    return $resolved
}

function Show-Page {
    begin { $line = 0 }
    process {
        $line++
        if ($line -ge $Start -and $line -lt ([long]$Start+$Limit)) {
            $s = [string]$_
            if ($Command -eq 'read') { $s = "$($line): $s" }
            if ($s.Length -gt $Width) { $s = $s.Substring(0,$Width-3)+'...' }
            $s
        }
    }
    end {
        $next = [long]$Start+$Limit
        if ($line -ge $next) { "[more: -Start $next; $line lines total]" }
        elseif ($line -eq 0) { '[no results]' }
        elseif ($line -lt $Start) { "[end: $line lines total]" }
    }
}

function Invoke-ReadGit {
    & git --no-optional-locks --literal-pathspecs -c "safe.directory=$($root.Replace('\','/'))" -c core.safecrlf=false -C $root @args
    if ($LASTEXITCODE -ne 0) { throw "Git read failed ($LASTEXITCODE)." }
}

$searchOptions = @('--glob','!third/**','--glob','!bin/**','--glob','!build-vs/**')
switch ($Command) {
    'read' {
        if (-not $Value) { throw 'Usage: context.ps1 read PATH' }
        Get-Content -LiteralPath (Resolve-Scope $Value) -Encoding UTF8 | Show-Page
    }
    'map' {
        Push-Location -LiteralPath $root
        try {
            $path = Resolve-Scope $(if ($Value) {$Value} else {$Scope})
            $relative = if ($path -eq $root) { '.' } else { $path.Substring($prefix.Length) }
            & rg --files @searchOptions -- $relative | Sort-Object | Show-Page
            if ($LASTEXITCODE -gt 1) { throw "File listing failed ($LASTEXITCODE)." }
        } finally { Pop-Location }
    }
    'find' {
        if (-not $Value) { throw 'Usage: context.ps1 find TEXT [-Scope PATH]' }
        Push-Location -LiteralPath $root
        try {
            $path = Resolve-Scope $Scope
            $relative = if ($path -eq $root) { '.' } else { $path.Substring($prefix.Length) }
            [string[]]$literal = if ($Regex) { @() } else { @('--fixed-strings') }
            & rg --line-number --with-filename --no-heading --color never @searchOptions @literal -- $Value $relative | Show-Page
            if ($LASTEXITCODE -gt 1) { throw "Search failed ($LASTEXITCODE)." }
        } finally { Pop-Location }
    }
    'changes' {
        $path = Resolve-Scope $(if ($Value) {$Value} else {$Scope})
        Invoke-ReadGit status --short --branch -- $path | Show-Page
    }
    'diff' {
        $path = Resolve-Scope $(if ($Value) {$Value} else {$Scope})
        [string[]]$options = if ($Staged) { @('--cached') } else { @() }
        Invoke-ReadGit diff --no-ext-diff --no-textconv --color=never @options -- $path | Show-Page
    }
    'today' {
        Invoke-ReadGit log --first-parent "--since=$((Get-Date).Date.ToString('o'))" --format='%h %ad %s' --date=format-local:'%H:%M' | Show-Page
    }
}

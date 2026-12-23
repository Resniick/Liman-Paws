# Looks for things that must not be in a public repository: folders and user names of this computer.
# Exits 1 if any file that Git follows or is about to follow holds one. Run it before every commit.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$latin = [Text.Encoding]::GetEncoding(28591)
$words = @($env:USERNAME, $root, ($root -replace '\\', '/'), $env:USERPROFILE, ($env:USERPROFILE -replace '\\', '/')) | Select-Object -Unique
$pattern = ($words | ForEach-Object { [regex]::Escape($_) }) -join '|'
$found = 0
Push-Location $root
try {
    foreach ($file in (git -c core.quotepath=off ls-files --cached --others --exclude-standard)) {
        if (-not (Test-Path -LiteralPath $file)) { continue }
        $text = $latin.GetString([IO.File]::ReadAllBytes((Join-Path $root $file)))
        # Unreal also writes text with two bytes per letter.
        if ($text -match $pattern -or ($text -replace "`0", '') -match $pattern) { Write-Host "$file holds '$($Matches[0])'"; $found++ }
    }
}
finally { Pop-Location }
Write-Host "$found files with private details"
if ($found) { exit 1 }
exit 0

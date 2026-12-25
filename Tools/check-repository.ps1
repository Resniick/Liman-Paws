# Small checks that need no Unreal: folders of a person, files that belong in Git LFS, dead links, and sounds without credits.
# Exits 1 if it finds anything. GitHub runs it on every push (.github/workflows/checks.yml).
# Assets are only looked into by Tools/find-private.ps1, on the computer that made them: on GitHub they are stand-ins from LFS.
param([string]$Root = (Split-Path $PSScriptRoot -Parent))
$ErrorActionPreference = 'Stop'
$largest = 1MB                                                        # for a file that is not in LFS
$wrong = 0
function Write-Wrong([string]$File, [string]$What) { Write-Host "$File $What"; $script:wrong++ }

Push-Location $Root
try {
    $files = @(git -c core.quotepath=off ls-files --cached --others --exclude-standard | Sort-Object -Unique)
    # Whether a file is there, capitals and all: Windows does not mind them, GitHub does.
    $there = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    foreach ($file in $files) {
        for ($at = $file; $at; $at = if ($at.Contains('/')) { $at.Substring(0, $at.LastIndexOf('/')) } else { '' }) { [void]$there.Add($at) }
    }

    # Files as Git keeps them. In LFS that is a note of some 130 bytes. No list goes to git through a pipe: Windows would add to each line.
    $lfs = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    git -c core.quotepath=off ls-files --cached ':(attr:filter=lfs)' | ForEach-Object { [void]$lfs.Add($_) }
    foreach ($line in (git -c core.quotepath=off ls-files --cached '--format=%(objectsize) %(path)')) {
        $size, $file = $line -split ' ', 2
        if ($lfs.Contains($file) -and [long]$size -gt 1024) { Write-Wrong $file 'is not in Git LFS, but should be' }
        elseif ([long]$size -gt $largest) { Write-Wrong $file "is $([math]::Round([long]$size / 1MB, 1)) MB and not in Git LFS" }
    }

    $person = '[A-Za-z]:[\\/]+Users[\\/]+[\w.-]+|/(?:home|Users)/[\w.-]+/'
    foreach ($file in $files) {
        if ($file -notmatch '\.(md|ps1|bat|py|h|cpp|cs|ini|uproject|uplugin|json|yml|yaml|txt|gitignore|gitattributes)$' -and $file -notlike 'LICENSE*') { continue }
        $path = Join-Path $Root $file
        if (-not (Test-Path -LiteralPath $path)) { continue }
        $text = [IO.File]::ReadAllText($path)
        if ($text -match $person) { Write-Wrong $file "holds the folder of a person: $($Matches[0])" }
        if ($file -notlike '*.md') { continue }
        $words = $text -replace '(?s)```.*?```', '' -replace '`[^`\r\n]*`', ''
        foreach ($link in [regex]::Matches($words, '\]\(<?([^)\s>]+)')) {
            $to = [Uri]::UnescapeDataString(($link.Groups[1].Value -split '#')[0])
            if (-not $to -or $to -match '^[a-z][a-z0-9+.-]*:') { continue }
            $parts = New-Object System.Collections.Generic.List[string]
            foreach ($part in ("$(if (-not $to.StartsWith('/')) { Split-Path $file -Parent })/$to" -split '[\\/]+')) {
                if ($part -eq '..' -and $parts.Count) { $parts.RemoveAt($parts.Count - 1) }
                elseif ($part -and $part -ne '.') { $parts.Add($part) }
            }
            if ($parts.Count -and -not $there.Contains($parts -join '/')) { Write-Wrong $file "links to $to, which is not there" }
        }
    }

    $credits = [IO.File]::ReadAllText((Join-Path $Root 'AUDIO_CREDITS.md'))
    foreach ($file in $files) {
        $name = ($file -split '/')[-1]
        if ($name -match '\.(mp3|wav|ogg|flac|m4a)$' -or $name -like 'SW_*.uasset') {
            if ($credits -notmatch "(?<!\w)$([regex]::Escape(($name -replace '\.uasset$', '')))(?!\w)") { Write-Wrong $file 'has no row in AUDIO_CREDITS.md' }
        }
    }
}
finally { Pop-Location }
Write-Host "$($files.Count) files, $wrong things wrong"
if ($wrong) { exit 1 }

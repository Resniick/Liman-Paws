<#
.SYNOPSIS
Moves the ambient music tracks from the repository root into SourceAudio/Music/Ambient.

.DESCRIPTION
Finds each track whatever its spacing, capitals or audio format, gives it one consistent
name, and records the file in AUDIO_CREDITS.md. Never overwrites a file. Safe to run again.
Exits 1 if a track is missing or a destination file is in the way.
#>
param([string]$Root = (Split-Path $PSScriptRoot -Parent))

$ErrorActionPreference = 'Stop'
$titles = 'Harbor at Daybreak', 'Morning in Antalya', 'Cobblestone Paws'
$extensions = '.mp3', '.wav', '.ogg', '.flac', '.m4a'
$ambient = Join-Path $Root 'SourceAudio\Music\Ambient'
$combat = Join-Path $Root 'SourceAudio\Music\Combat'
$problems = 0

function Get-Slug([string]$Name) { ($Name.Trim().ToLowerInvariant() -replace '[\s\-_]+', '_') }

function Find-Track([string]$Folder, [string]$Slug) {
    Get-ChildItem -LiteralPath $Folder -File |
        Where-Object { $extensions -contains $_.Extension.ToLowerInvariant() -and (Get-Slug $_.BaseName) -eq $Slug } |
        Select-Object -First 1
}

function Move-Track([IO.FileInfo]$Source, [string]$Destination) {
    $tracked = $false
    if (Test-Path -LiteralPath (Join-Path $Root '.git')) {
        $tracked = [bool](& git -C $Root ls-files -- $Source.Name)
    }
    if ($tracked) {
        & git -C $Root mv -- $Source.FullName $Destination
        if ($LASTEXITCODE -ne 0) { throw "git mv failed for $($Source.Name)" }
    }
    else { Move-Item -LiteralPath $Source.FullName -Destination $Destination }
}

New-Item -ItemType Directory -Path $ambient, $combat -Force | Out-Null
$keep = Join-Path $combat '.gitkeep'
if (-not (Test-Path -LiteralPath $keep)) { New-Item -ItemType File -Path $keep | Out-Null }

$creditsPath = Join-Path $Root 'AUDIO_CREDITS.md'
$credits = [IO.File]::ReadAllText($creditsPath)
$updated = $credits

foreach ($title in $titles) {
    $slug = Get-Slug $title
    $source = Find-Track $Root $slug
    $existing = Find-Track $ambient $slug

    if ($source -and $existing) {
        Write-Host "In the way: $title is already at $($existing.FullName). Left both files alone."
        $problems++
    }
    elseif ($source) {
        $destination = Join-Path $ambient ($slug + $source.Extension.ToLowerInvariant())
        Move-Track $source $destination
        $existing = Get-Item -LiteralPath $destination
        Write-Host "Moved: $title"
    }
    elseif ($existing) { Write-Host "Already in place: $title" }
    else {
        Write-Host "Missing: $title was not found in the root or in SourceAudio/Music/Ambient."
        $problems++
    }

    if ($existing) {
        $row = '(?m)^\| ' + [regex]::Escape($title) + ' \| [^|\r\n]* \|'
        $updated = [regex]::Replace($updated, $row, "| $title | ``SourceAudio/Music/Ambient/$($existing.Name)`` |")
    }
}

if ($updated -ne $credits) {
    [IO.File]::WriteAllText($creditsPath, $updated, (New-Object Text.UTF8Encoding $false))
}

if ($problems -gt 0) { exit 1 }
exit 0

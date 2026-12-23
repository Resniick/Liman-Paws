# Runs Tools/move-audio.ps1 against throwaway folders. Exits 1 if any check fails.
$ErrorActionPreference = 'Stop'
$script = Join-Path (Split-Path $PSScriptRoot -Parent) 'move-audio.ps1'
$failures = 0

function Assert-True([bool]$Condition, [string]$Message) {
    if ($Condition) { Write-Host "  ok    $Message" }
    else { Write-Host "  FAIL  $Message"; $script:failures++ }
}

function New-Fixture([string[]]$Files) {
    $root = Join-Path ([IO.Path]::GetTempPath()) ("liman-audio-" + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $root | Out-Null
    foreach ($file in $Files) { [IO.File]::WriteAllText((Join-Path $root $file), "audio:$file") }
    $credits = "| Track | File | Notes |`n|---|---|---|`n" +
        "| Harbor at Daybreak | _not added yet_ | chill |`n" +
        "| Morning in Antalya | _not added yet_ | chill |`n" +
        "| Cobblestone Paws | _not added yet_ | chill |`n"
    [IO.File]::WriteAllText((Join-Path $root 'AUDIO_CREDITS.md'), $credits)
    return $root
}

function Invoke-Move([string]$Root) {
    $output = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $script -Root $Root | Out-String
    return [pscustomobject]@{ Code = $LASTEXITCODE; Output = $output }
}

function Get-Snapshot([string]$Root) {
    Get-ChildItem $Root -Recurse -File | Where-Object { $_.FullName -notlike '*\.git\*' } |
        Sort-Object FullName | ForEach-Object { "$($_.FullName)=$([IO.File]::ReadAllText($_.FullName))" } | Out-String
}

$ambient = 'SourceAudio\Music\Ambient'

Write-Host 'name and extension variations are found and given one consistent name'
$root = New-Fixture 'Harbor at Daybreak.wav', 'morning-in-antalya.mp3', 'cobblestone_paws.mp3'
$run = Invoke-Move $root
Assert-True ($run.Code -eq 0) 'exits 0'
Assert-True (Test-Path "$root\$ambient\harbor_at_daybreak.wav") 'spaces and capitals'
Assert-True (Test-Path "$root\$ambient\morning_in_antalya.mp3") 'hyphens'
Assert-True (Test-Path "$root\$ambient\cobblestone_paws.mp3") 'underscores'
Assert-True (-not (Test-Path "$root\*.mp3") -and -not (Test-Path "$root\*.wav")) 'nothing left in the root'
Assert-True (Test-Path "$root\SourceAudio\Music\Combat\.gitkeep") 'combat placeholder exists'
$credits = [IO.File]::ReadAllText("$root\AUDIO_CREDITS.md")
Assert-True ($credits.Contains('| Harbor at Daybreak | `SourceAudio/Music/Ambient/harbor_at_daybreak.wav` | chill |')) 'credits name the real file'
Assert-True (-not $credits.Contains('not added yet')) 'every credit row is filled in'

Write-Host 'a second run changes nothing'
$before = Get-Snapshot $root
$run = Invoke-Move $root
Assert-True ($run.Code -eq 0) 'exits 0'
Assert-True ((Get-Snapshot $root) -eq $before) 'files are identical'
Remove-Item $root -Recurse -Force

Write-Host 'a missing track is named and the others still move'
$root = New-Fixture 'harbor_at_daybreak.mp3', 'cobblestone_paws.mp3'
$run = Invoke-Move $root
Assert-True ($run.Code -eq 1) 'exits 1'
Assert-True ($run.Output.Contains('Morning in Antalya')) 'names the missing track'
Assert-True (Test-Path "$root\$ambient\cobblestone_paws.mp3") 'found tracks are moved'
Remove-Item $root -Recurse -Force

Write-Host 'an existing destination file is never overwritten'
$root = New-Fixture 'harbor_at_daybreak.mp3', 'morning_in_antalya.mp3', 'cobblestone_paws.mp3'
New-Item -ItemType Directory -Path "$root\$ambient" -Force | Out-Null
[IO.File]::WriteAllText("$root\$ambient\harbor_at_daybreak.mp3", 'original')
$run = Invoke-Move $root
Assert-True ($run.Code -eq 1) 'exits 1'
Assert-True ([IO.File]::ReadAllText("$root\$ambient\harbor_at_daybreak.mp3") -eq 'original') 'destination is untouched'
Assert-True (Test-Path "$root\harbor_at_daybreak.mp3") 'the root copy is kept'
Remove-Item $root -Recurse -Force

Write-Host 'tracked files are moved through git'
$root = New-Fixture 'harbor_at_daybreak.mp3', 'morning_in_antalya.mp3', 'cobblestone_paws.mp3'
& git -C $root init -q
& git -C $root add harbor_at_daybreak.mp3
$run = Invoke-Move $root
$staged = & git -C $root ls-files
Assert-True ($run.Code -eq 0) 'exits 0'
Assert-True ($staged -contains 'SourceAudio/Music/Ambient/harbor_at_daybreak.mp3') 'git knows the new path'
Assert-True ($staged -notcontains 'harbor_at_daybreak.mp3') 'git forgot the old path'
Remove-Item $root -Recurse -Force

if ($failures -gt 0) { Write-Host "$failures check(s) failed"; exit 1 }
Write-Host 'all checks passed'
exit 0

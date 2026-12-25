# Runs Tools/check-repository.ps1 against throwaway repositories, each with one mistake. Exits 1 if any check fails.
$ErrorActionPreference = 'Stop'
$script = Join-Path (Split-Path $PSScriptRoot -Parent) 'check-repository.ps1'
$shell = (Get-Process -Id $PID).Path
$failures = 0

function Assert-True([bool]$Condition, [string]$Message) {
    if ($Condition) { Write-Host "  ok    $Message" }
    else { Write-Host "  FAIL  $Message"; $script:failures++ }
}

function New-Fixture([hashtable]$Files) {
    $root = Join-Path ([IO.Path]::GetTempPath()) ("liman-check-" + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $root | Out-Null
    $all = @{
        '.gitattributes'                   = "*.mp3 filter=lfs diff=lfs merge=lfs -text`n*.uasset filter=lfs diff=lfs merge=lfs -text`n"
        'AUDIO_CREDITS.md'                 = "| Song | ``Sound/song.mp3`` | in the game ``SW_Song`` |`n"
        'Sound/song.mp3'                   = "version https://git-lfs.github.com/spec/v1`n"
        'Content/SW_Song.uasset'           = "version https://git-lfs.github.com/spec/v1`n"
        'README.md'                        = "[plan](docs/plan.md#later) [site](https://example.com) [here](#top) ``[code](no.md)```n"
        'docs/plan.md'                     = "[back](../README.md) [folder](../docs)`n"
    }
    foreach ($name in $Files.Keys) { $all[$name] = $Files[$name] }
    foreach ($name in $all.Keys) {
        $path = Join-Path $root $name
        New-Item -ItemType Directory -Force -Path (Split-Path $path -Parent) | Out-Null
        [IO.File]::WriteAllText($path, $all[$name])
    }
    git -C $root init --quiet
    # As if Git LFS were not installed: files go in as they are.
    git -C $root -c core.autocrlf=false -c filter.lfs.process= -c filter.lfs.clean= -c filter.lfs.required=false add --all
    return $root
}

function Test-Fixture([string]$What, [hashtable]$Files, [string]$Expected) {
    $root = New-Fixture $Files
    try {
        $output = & $shell -NoProfile -ExecutionPolicy Bypass -File $script -Root $root | Out-String
        if ($Expected) { Assert-True ($LASTEXITCODE -eq 1 -and $output -like "*$Expected*") $What }
        else { Assert-True ($LASTEXITCODE -eq 0) $What }
    }
    finally { Remove-Item -Recurse -Force -LiteralPath $root }
}

# Put together here, so that this file does not hold what it looks for.
$windows = 'C:' + '\Users\' + 'somebody\game'
$linux = '/ho' + 'me/somebody/game'
Test-Fixture 'a good repository passes' @{} ''
Test-Fixture 'a Windows folder of a person' @{ 'Tools/a.py' = "x = r'$windows'" } 'Tools/a.py'
Test-Fixture 'the same with other slashes' @{ 'Tools/a.py' = "x = '$($windows -replace '\\', '/')'" } 'Tools/a.py'
Test-Fixture 'a Linux folder of a person' @{ 'Tools/a.py' = "x = '$linux'" } 'Tools/a.py'
Test-Fixture 'an asset that is not in LFS' @{ 'Content/SM_Big.uasset' = 'x' * 5000 } 'Content/SM_Big.uasset'
Test-Fixture 'a large file of a kind LFS does not know' @{ 'Content/model.xyz' = 'x' * 1100000 } 'Content/model.xyz'
Test-Fixture 'a link to a file that is not there' @{ 'docs/plan.md' = '[gone](gone.md)' } 'gone.md'
Test-Fixture 'a link in the wrong case, which only Windows forgives' @{ 'docs/plan.md' = '[back](../readme.md)' } '../readme.md'
Test-Fixture 'a picture that is not there' @{ 'README.md' = '![cat](docs/cat.jpg)' } 'docs/cat.jpg'
Test-Fixture 'music without credits' @{ 'Sound/other.mp3' = 'version https://git-lfs' } 'Sound/other.mp3'
Test-Fixture 'imported music without credits' @{ 'Content/SW_Other.uasset' = 'version https://git-lfs' } 'Content/SW_Other.uasset'

Write-Host "$failures failed"
if ($failures) { exit 1 }

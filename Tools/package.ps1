# Builds the version people download: Builds/Windows, and a zip when -Zip is given. Close the editor first.
# -SkipBuild checks and zips the last build again without rebuilding it.
param([switch]$Zip, [switch]$SkipBuild)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$engine = & (Join-Path $PSScriptRoot 'find-engine.ps1')
$builds = Join-Path $root 'Builds'
$output = Join-Path $builds 'Windows'
if (-not $SkipBuild) {
    if (Test-Path -LiteralPath $output) { Remove-Item -LiteralPath $output -Recurse -Force }
    & (Join-Path $engine 'Engine\Build\BatchFiles\RunUAT.bat') BuildCookRun "-project=$root\LimanPaws.uproject" `
        -noP4 -unattended -utf8output -platform=Win64 -clientconfig=Shipping `
        -build -cook -stage -pak -iostore -compressed -prereqs -nodebuginfo `
        -archive "-archivedirectory=$builds"
    if ($LASTEXITCODE -ne 0) { Write-Host 'Packaging failed.'; exit 1 }
}

# Epic marks some plugins as not redistributable. None of them may be part of the download.
$receipt = Get-Content -LiteralPath (Join-Path $root 'Binaries\Win64\LimanPaws-Win64-Shipping.target') -Raw | ConvertFrom-Json
$problems = @()
foreach ($file in Get-ChildItem -LiteralPath (Join-Path $engine 'Engine\Plugins') -Recurse -Filter '*.uplugin') {
    if ($receipt.BuildPlugins -notcontains $file.BaseName) { continue }
    # Searched as text, because some of the engine's own plugin files are not strict JSON.
    if ([IO.File]::ReadAllText($file.FullName) -match '"NoRedist"\s*:\s*true') { $problems += "$($file.BaseName) may not be redistributed but is part of the game" }
}
if (Get-ChildItem -LiteralPath $output -Recurse -File | Where-Object { $_.FullName -match 'ModelContextProtocol|Toolset' }) {
    $problems += 'AI tool files were packaged'
}
if ($problems) { $problems | ForEach-Object { Write-Host "Problem: $_" }; exit 1 }

$size = (Get-ChildItem -LiteralPath $output -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ("Packaged {0:N0} MB in {1}" -f ($size / 1MB), $output)

if ($Zip) {
    $config = Get-Content -LiteralPath (Join-Path $root 'Config\DefaultGame.ini') -Raw
    $version = [regex]::Match($config, '(?m)^ProjectVersion=(\S+)').Groups[1].Value
    foreach ($file in 'LICENSE', 'AUDIO_CREDITS.md') { Copy-Item -LiteralPath (Join-Path $root $file) -Destination $output }
    $archive = Join-Path $builds "LimanPaws-$version-win64.zip"
    if (Test-Path -LiteralPath $archive) { Remove-Item -LiteralPath $archive -Force }
    & tar.exe -a -c -f $archive -C $builds Windows
    if ($LASTEXITCODE -ne 0) { Write-Host 'Making the zip failed.'; exit 1 }
    $zipSize = (Get-Item -LiteralPath $archive).Length
    Write-Host ("Zip: {0} ({1:N0} MB)" -f $archive, ($zipSize / 1MB))
    if ($zipSize -ge 2GB) { Write-Host 'The zip is over the 2 GiB limit for GitHub releases.'; exit 1 }
}
exit 0

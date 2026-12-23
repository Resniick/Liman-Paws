# Builds the version people download: Builds/LimanPaws, and a zip when -Zip is given. Close the editor first.
# -SkipBuild checks and zips the last build again without rebuilding it.
param([switch]$Zip, [switch]$SkipBuild)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$engine = & (Join-Path $PSScriptRoot 'find-engine.ps1')
$builds = Join-Path $root 'Builds'
$output = Join-Path $builds 'LimanPaws'
if (-not $SkipBuild) {
    foreach ($old in $output, (Join-Path $builds 'Windows')) {
        if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force }
    }
    & (Join-Path $engine 'Engine\Build\BatchFiles\RunUAT.bat') BuildCookRun "-project=$root\LimanPaws.uproject" `
        -noP4 -unattended -utf8output -platform=Win64 -clientconfig=Shipping `
        -build -cook -stage -pak -iostore -compressed -prereqs -nodebuginfo `
        -archive "-archivedirectory=$builds"
    if ($LASTEXITCODE -ne 0) { Write-Host 'Packaging failed.'; exit 1 }
    Rename-Item -LiteralPath (Join-Path $builds 'Windows') -NewName 'LimanPaws' # A clearer name for the people who unzip it.
}

# What an earlier run added is left out of the checks below and added again at the end.
$licenses = Join-Path $output 'ThirdPartyLicenses'
if (Test-Path -LiteralPath $licenses) { Remove-Item -LiteralPath $licenses -Recurse -Force }
# Only for finding mistakes in graphics code. Players do not need it.
Get-ChildItem -LiteralPath $output -Recurse -Filter 'd3d12SDKLayers.dll' | Remove-Item -Force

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
# Unreal writes the engine's folder into the program, and with it the Windows user name of the person who built it.
# It is only used in error messages and while developing, so the name is overwritten with x's of the same length.
$latin = [Text.Encoding]::GetEncoding(28591) # One character per byte, so positions in the text are positions in the file.
$user = Split-Path $env:USERPROFILE -Leaf
foreach ($file in Get-ChildItem -LiteralPath $output -Recurse -File) {
    $bytes = [IO.File]::ReadAllBytes($file.FullName)
    $text = $latin.GetString($bytes)
    $changed = $false
    foreach ($encoding in [Text.Encoding]::UTF8, [Text.Encoding]::Unicode) {
        foreach ($slash in '\', '/') {
            $before = $latin.GetString($encoding.GetBytes("Users$slash"))
            $name = $latin.GetString($encoding.GetBytes($user))
            for ($at = $text.IndexOf($before + $name, [StringComparison]::OrdinalIgnoreCase); $at -ge 0; $at = $text.IndexOf($before + $name, $at + 1, [StringComparison]::OrdinalIgnoreCase)) {
                if ($file.Extension -ne '.exe') { $problems += "$($file.Name) names a folder of the person who built it"; break }
                $cover = $encoding.GetBytes('x' * $user.Length)
                if ($cover.Length -ne $name.Length) { $problems += "$($file.Name) names the person who built it, in letters this script cannot cover"; break }
                [Array]::Copy($cover, 0, $bytes, $at + $before.Length, $cover.Length)
                $changed = $true
            }
        }
    }
    if ($changed) { [IO.File]::WriteAllBytes($file.FullName, $bytes); Write-Host "Covered the user name in $($file.Name)" }
}
if ($problems) { $problems | ForEach-Object { Write-Host "Problem: $_" }; exit 1 }

$size = (Get-ChildItem -LiteralPath $output -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ("Packaged {0:N0} MB in {1}" -f ($size / 1MB), $output)

if ($Zip) {
    $config = Get-Content -LiteralPath (Join-Path $root 'Config\DefaultGame.ini') -Raw
    $version = [regex]::Match($config, '(?m)^ProjectVersion=(\S+)').Groups[1].Value
    # Text files get endings that Windows shows without asking which program to use.
    foreach ($file in @{ 'LICENSE' = 'LICENSE.txt'; 'AUDIO_CREDITS.md' = 'AUDIO_CREDITS.txt'; 'LEGAL.md' = 'LEGAL.txt' }.GetEnumerator()) {
        Copy-Item -LiteralPath (Join-Path $root $file.Key) -Destination (Join-Path $output $file.Value)
    }
    # Licenses of the software inside Unreal. Copied from the engine here, because they do not belong in our repository.
    Copy-Item -LiteralPath (Join-Path $engine 'Engine\Source\ThirdParty\Licenses') -Destination $licenses -Recurse
    if (-not (Test-Path -LiteralPath (Join-Path $output 'NOTICES.txt'))) { Write-Host "Unreal's own notices are missing."; exit 1 }
    if (-not (Test-Path -LiteralPath (Join-Path $licenses 'ROBOTO_License.txt'))) { Write-Host 'The font license is missing.'; exit 1 }
    Get-ChildItem -LiteralPath $output -Filter 'Manifest_*.txt' | Remove-Item # Lists for the packager, of no use to players.
    $archive = Join-Path $builds "LimanPaws-$version-win64.zip"
    if (Test-Path -LiteralPath $archive) { Remove-Item -LiteralPath $archive -Force }
    & "$env:SystemRoot\System32\tar.exe" -a -c -f $archive -C $builds LimanPaws
    if ($LASTEXITCODE -ne 0) { Write-Host 'Making the zip failed.'; exit 1 }
    $zipSize = (Get-Item -LiteralPath $archive).Length
    Write-Host ("Zip: {0} ({1:N0} MB)" -f $archive, ($zipSize / 1MB))
    if ($zipSize -ge 2GB) { Write-Host 'The zip is over the 2 GiB limit for GitHub releases.'; exit 1 }
}
exit 0

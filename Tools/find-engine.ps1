# Prints the folder of the Unreal Engine version named in LimanPaws.uproject.
$ErrorActionPreference = 'Stop'
$project = Join-Path (Split-Path $PSScriptRoot -Parent) 'LimanPaws.uproject'
$version = (Get-Content -LiteralPath $project -Raw | ConvertFrom-Json).EngineAssociation

$candidates = @()
$builds = Get-ItemProperty 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
if ($builds) { $candidates += $builds.$version }
$installed = Get-ItemProperty "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$version" -ErrorAction SilentlyContinue
if ($installed) { $candidates += $installed.InstalledDirectory }
$launcher = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
if (Test-Path -LiteralPath $launcher) {
    $candidates += (Get-Content -LiteralPath $launcher -Raw | ConvertFrom-Json).InstallationList |
        Where-Object { $_.AppName -eq "UE_$version" } | ForEach-Object { $_.InstallLocation }
}

foreach ($folder in $candidates) {
    if ($folder -and (Test-Path -LiteralPath (Join-Path $folder 'Engine\Build\BatchFiles\Build.bat'))) {
        return $folder
    }
}
throw "Unreal Engine $version was not found. Install it from the Epic Games Launcher."

# Runs an asset-making Python script inside Unreal, without opening a window. Close the editor first.
# Exits 1 if the script raises an error, does not reach its end, or makes a material that does not work.
param([Parameter(Mandatory)][string]$Script)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$engine = & (Join-Path $PSScriptRoot 'find-engine.ps1')
$path = (Resolve-Path -LiteralPath $Script).Path -replace '\\', '/'
$name = [IO.Path]::GetFileNameWithoutExtension($path)
# Scripts that make a part of their assets can run at the same time, so each part has its own log.
$part = $name + $(if ($env:LIMAN_ONLY) { '-' + ($env:LIMAN_ONLY -replace '\W+', '-') })
$log = Join-Path $root "Saved\Logs\Script-$part.log"

$arguments = @(
    "`"$root\LimanPaws.uproject`"", '-run=pythonscript', "-script=`"$path`"", "-abslog=`"$log`"",
    '-DisablePlugins=AllToolsets,ModelContextProtocol',
    '-unattended', '-nosplash', '-nopause', '-AllowCommandletRendering'
)
$editor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$stdout = Join-Path $env:TEMP "liman-script-$part.txt"
Start-Process -FilePath $editor -ArgumentList $arguments -NoNewWindow -Wait -RedirectStandardOutput $stdout

$lines = Get-Content -LiteralPath $log -Encoding UTF8

# Show what the script itself printed, not the engine's start-up and shut-down messages.
$inScript = $false
foreach ($line in $lines) {
    if ($line -match 'Running Python script:') { $inScript = $true; continue }
    if ($line -match 'Python script executed') { $inScript = $false }
    if ($inScript -and $line -match 'LogPython: (.*)$') { Write-Host $Matches[1] }
}
if ($lines -match 'LogPython: Error') { Write-Host "$name failed. See $log"; exit 1 }
if (-not ($lines -match "LogPython: $name done")) { Write-Host "$name stopped before its end. See $log"; exit 1 }
# Unreal only warns about a broken material, and draws grey squares instead.
$broken = @($lines -match 'Failed to compile Material')
if ($broken) { Write-Host "$name made a material that does not compile: $($broken[0])"; exit 1 }
exit 0

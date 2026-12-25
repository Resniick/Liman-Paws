# Starts the game as it is in this folder right now, not the packaged one in Builds. Needs Unreal, and compiles first if the code has changed.
$ErrorActionPreference = 'Stop'
$tools = Join-Path $PSScriptRoot 'Tools'

& (Join-Path $tools 'build.ps1')
if ($LASTEXITCODE -ne 0) {
    Write-Host 'The game could not be compiled, so it was not started. If Unreal is open, close it and try again.'
    Read-Host 'Press Enter to close'
    exit 1
}

# The AI connection plugins are not needed to play and slow the start.
$arguments = @("`"$PSScriptRoot\LimanPaws.uproject`"", '-game', '-DisablePlugins=AllToolsets,ModelContextProtocol')
Start-Process -FilePath (Join-Path (& (Join-Path $tools 'find-engine.ps1')) 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $arguments
Write-Host 'Starting Liman Paws. The first picture can take half a minute.'

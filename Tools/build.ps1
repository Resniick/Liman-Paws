# Compiles the project. Close the editor first.
param(
    [ValidateSet('LimanPawsEditor', 'LimanPaws')][string]$Target = 'LimanPawsEditor',
    [ValidateSet('Development', 'DebugGame', 'Shipping')][string]$Configuration = 'Development'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$engine = & (Join-Path $PSScriptRoot 'find-engine.ps1')
& (Join-Path $engine 'Engine\Build\BatchFiles\Build.bat') $Target Win64 $Configuration "-Project=$root\LimanPaws.uproject" -WaitMutex
exit $LASTEXITCODE

# Compiles the project. Close the editor first.
# Unreal compiles files that are being changed one by one, and all others merged into one, where two files must not use
# the same name for different things. -Merged compiles everything merged, as it will be once it is committed. Shipping
# always does.
param(
    [ValidateSet('LimanPawsEditor', 'LimanPaws')][string]$Target = 'LimanPawsEditor',
    [ValidateSet('Development', 'DebugGame', 'Shipping')][string]$Configuration = 'Development',
    [switch]$Merged
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$engine = & (Join-Path $PSScriptRoot 'find-engine.ps1')
$merging = @(if ($Merged -or $Configuration -eq 'Shipping') { '-DisableAdaptiveUnity' })
& (Join-Path $engine 'Engine\Build\BatchFiles\Build.bat') $Target Win64 $Configuration "-Project=$root\LimanPaws.uproject" -WaitMutex $merging
exit $LASTEXITCODE

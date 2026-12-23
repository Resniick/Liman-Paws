# Runs a script from Tools/blender without opening a window. Words after the script are passed on to it.
# Exits 1 if the script raises an error or does not reach its end.
param([Parameter(Mandatory)][string]$Script, [Parameter(ValueFromRemainingArguments)][string[]]$Words)
$ErrorActionPreference = 'Stop'
$blender = Get-Command blender -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $blender) {
    $blender = Get-ChildItem (Join-Path $env:ProgramFiles 'Blender Foundation\Blender *\blender.exe') -ErrorAction SilentlyContinue |
        Sort-Object { [version]$_.VersionInfo.ProductVersion } | Select-Object -Last 1 -ExpandProperty FullName
}
if (-not $blender) { throw 'Blender was not found. Install it from blender.org.' }
$path = (Resolve-Path -LiteralPath $Script).Path
$lines = & $blender --background --factory-startup --python-exit-code 1 --python $path -- $Words
$code = $LASTEXITCODE
$lines | Where-Object { $_ -match '^LOOK|Error|Traceback|File "' } | ForEach-Object { Write-Host ($_ -replace '^LOOK ', '') }
if ($code -ne 0 -or -not ($lines -match '^DONE')) { Write-Host "$Script stopped before its end."; exit 1 }
exit 0

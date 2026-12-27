# Compiles Tools/chess/train.cpp with the game's chess engine and trains the old man's network.
# -Check only tests the rules. -Probe says whether a training learns anything, without keeping it. Needs the C++ compiler the game is built with.
param([switch]$Check, [switch]$Probe, [int]$Generations = 4, [int]$Games = 20000)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$out = Join-Path $root 'Saved\Chess'
New-Item -ItemType Directory -Force $out | Out-Null

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$studio = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $studio) { throw 'No C++ compiler was found.' }
$vcvars = Join-Path $studio 'VC\Auxiliary\Build\vcvars64.bat'
$source = Join-Path $root 'Source\LimanPaws'
$files = "`"$root\Tools\chess\train.cpp`" `"$source\Chess\ChessBoard.cpp`" `"$source\Chess\ChessSearch.cpp`""
$script = Join-Path $out 'compile.cmd'
"@call `"$vcvars`" >nul`r`n@cl /nologo /std:c++20 /O2 /arch:AVX2 /fp:fast /EHsc /GL /I `"$source`" $files /Fe:train.exe" | Set-Content -LiteralPath $script -Encoding Default
Push-Location $out
try {
    & $script
    if ($LASTEXITCODE -ne 0) { throw 'The trainer did not compile.' }
    if ($Check) { .\train.exe check }
    elseif ($Probe) { .\train.exe probe $Games }
    else { .\train.exe train (Join-Path $source 'Chess\ChessWeights.inl') $Generations $Games }
    exit $LASTEXITCODE
} finally { Pop-Location }

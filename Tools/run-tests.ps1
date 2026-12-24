# Runs the automated tests without opening a window.
# Exits 1 if any test fails, if no test ran at all, or if a material does not compile.
# -Render draws for real, for the picture checks: run-tests.ps1 -Filter LimanVisual -Render saves pictures to
# Saved/Pictures. They are for looking at, so they are not part of the normal run.
# -Game plays the real game instead of the editor, with its own save, for run-tests.ps1 -Filter LimanScreen -Game.
# -Size is how large the game is drawn then.
# Several filters can be given at once with a + between them.
param([string]$Filter = 'LimanPaws', [switch]$ShowInfo, [switch]$Render, [switch]$Game, [string]$Size = '1280x720')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$engine = & (Join-Path $PSScriptRoot 'find-engine.ps1')
# Separate folders per filter, so different groups of tests can run side by side.
$name = $Filter -replace '[^A-Za-z0-9.]', '_'
if ($name.Length -gt 60) { $name = '{0}_{1:x8}' -f $name.Substring(0, 50), $Filter.GetHashCode() } # Windows has a limit for paths.
$report = Join-Path $root "Saved\TestReport\$name"
$log = Join-Path $root "Saved\Logs\Tests-$name.log"
if (Test-Path -LiteralPath $report) { Remove-Item -LiteralPath $report -Recurse -Force }

$wide, $high = $Size -split 'x'
# In the editor, start on an empty map: a map that is already open cannot be played by a test.
$start = if ($Game) { "-game -windowed -ResX=$wide -ResY=$high -ForceRes -UserDir=`"$root/Saved/GameTest/`"" } else { '/Engine/Maps/Entry -NoLiveCoding' }

if ($Game) {
    # A new game every time, in a folder only this test uses.
    $saves = Join-Path $root 'Saved\GameTest\Saved\SaveGames'
    if (Test-Path -LiteralPath $saves) { Remove-Item -LiteralPath $saves -Recurse -Force }
}

# The AI connection plugins are not needed here and slow the start.
$arguments = @(
    "`"$root\LimanPaws.uproject`"", $start,
    "-ExecCmds=`"Automation RunTests $Filter; Quit`"",
    '-TestExit="Automation Test Queue Empty"',
    "-ReportExportPath=`"$report`"",
    "-abslog=`"$log`"",
    '-DisablePlugins=AllToolsets,ModelContextProtocol',
    $(if ($Render -or $Game) { '-RenderOffscreen' } else { '-nullrhi' }),
    '-unattended', '-nosound', '-nosplash', '-nopause'
)
$editor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$process = Start-Process -FilePath $editor -ArgumentList $arguments -NoNewWindow -PassThru -Wait -RedirectStandardOutput (Join-Path $env:TEMP "liman-tests-$name.txt")

$index = Join-Path $report 'index.json'
if (-not (Test-Path -LiteralPath $index)) {
    Write-Host "No test report was written (editor exit code $($process.ExitCode)). See $log"
    exit 1
}
$result = [IO.File]::ReadAllText($index) | ConvertFrom-Json
foreach ($test in $result.tests) {
    Write-Host ("{0,-8} {1}" -f $test.state, $test.fullTestPath)
    foreach ($entry in $test.entries) {
        if ($entry.event.type -ne 'Info' -or $ShowInfo) { Write-Host "         $($entry.event.type): $($entry.event.message)" }
    }
}
$passed = [int]$result.succeeded + [int]$result.succeededWithWarnings
Write-Host "$passed passed, $($result.failed) failed, $($result.notRun) not run"
if ($passed -eq 0 -or $result.failed -gt 0 -or $result.notRun -gt 0) { exit 1 }
$broken = @([IO.File]::ReadAllLines($log) -match 'Failed to compile Material')
if ($broken) { Write-Host "A material does not compile, so it is drawn as grey squares: $($broken[0])"; exit 1 }
exit 0

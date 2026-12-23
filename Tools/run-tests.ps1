# Runs the automated tests without opening a window.
# Exits 1 if any test fails, or if no test ran at all.
param([string]$Filter = 'LimanPaws', [switch]$ShowInfo)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$engine = & (Join-Path $PSScriptRoot 'find-engine.ps1')
# Separate folders per filter, so different groups of tests can run side by side.
$name = $Filter -replace '[^A-Za-z0-9.]', '_'
$report = Join-Path $root "Saved\TestReport\$name"
$log = Join-Path $root "Saved\Logs\Tests-$name.log"
if (Test-Path -LiteralPath $report) { Remove-Item -LiteralPath $report -Recurse -Force }

# The AI connection plugins are not needed here and slow the start.
$arguments = @(
    "`"$root\LimanPaws.uproject`"",
    "-ExecCmds=`"Automation RunTests $Filter; Quit`"",
    '-TestExit="Automation Test Queue Empty"',
    "-ReportExportPath=`"$report`"",
    "-abslog=`"$log`"",
    '-DisablePlugins=AllToolsets,ModelContextProtocol',
    '-unattended', '-nullrhi', '-nosound', '-nosplash', '-nopause', '-NoLiveCoding'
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
exit 0

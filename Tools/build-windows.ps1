$ErrorActionPreference = 'Stop'

$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    throw 'Visual Studio Installer was not found.'
}
$visualStudio = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $visualStudio) {
    throw 'Visual Studio C++ x64 toolchain was not found.'
}
$devCommand = Join-Path $visualStudio 'Common7\Tools\VsDevCmd.bat'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build\nmake-release'
$line = '"{0}" -arch=x64 && cmake -S "{1}" -B "{2}" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release && cmake --build "{2}"' -f $devCommand, $root, $build
& cmd.exe /d /s /c $line
if ($LASTEXITCODE -ne 0) { throw "LB-303 compilation failed: $LASTEXITCODE" }
Write-Host "Built: $build\LB303_artefacts\Release\VST3\LB-303.vst3"

$searchTest = Join-Path $build 'LB303SearchTest.exe'
if (-not (Test-Path -LiteralPath $searchTest)) {
    throw "Incremental search test missing: $searchTest"
}
& $searchTest
if ($LASTEXITCODE -ne 0) { throw "Incremental search test failed: $LASTEXITCODE" }
Write-Host "PASS: LB-303 incremental parameter search test"

$freeLfoTest = Join-Path $build 'LB303FreeLfoTest.exe'
if (-not (Test-Path -LiteralPath $freeLfoTest)) {
    throw "Free LFO host-start test missing: $freeLfoTest"
}
& $freeLfoTest
if ($LASTEXITCODE -ne 0) { throw "Free LFO host-start test failed: $LASTEXITCODE" }
Write-Host "PASS: LB-303 host transport Free LFO start test"

$delayResetTest = Join-Path $build 'LB303DelayResetTest.exe'
if (-not (Test-Path -LiteralPath $delayResetTest)) {
    throw "Classic delay reset test missing: $delayResetTest"
}
& $delayResetTest
if ($LASTEXITCODE -ne 0) { throw "Classic delay reset test failed: $LASTEXITCODE" }
Write-Host "PASS: LB-303 explicit Classic Delay reset restores parameters"

$previewIsolationTest = Join-Path $build 'LB303StepPreviewFxIsolationTest.exe'
if (-not (Test-Path -LiteralPath $previewIsolationTest)) {
    throw "FX-isolation test missing: $previewIsolationTest"
}
& $previewIsolationTest
if ($LASTEXITCODE -ne 0) { throw "Step preview FX-isolation test failed: $LASTEXITCODE" }
Write-Host "PASS: micro-preview preserves Classic Delay glide and wet tail"

$holdTest = Join-Path $build 'LB303HoldEnvelopeTest.exe'
if (-not (Test-Path -LiteralPath $holdTest)) {
    throw "AHDSR Hold test missing: $holdTest"
}
& $holdTest
if ($LASTEXITCODE -ne 0) { throw "AHDSR Hold test failed: $LASTEXITCODE" }
Write-Host "PASS: LB-303 independent AHDSR Hold envelopes"

# TEST2.4.76: fail the GitHub build if timing, notes, velocity memory,
# tied accent or missing Note Off recovery ever regress.
foreach ($name in @('LB303SequencerResilienceTest', 'LB303TiedAccentTest',
                    'LB303MidiStepRecoveryTest', 'LB303VelocityStateTest')) {
    $test = Join-Path $build ($name + '.exe')
    if (-not (Test-Path -LiteralPath $test)) { throw "Required regression test missing: $test" }
    & $test
    if ($LASTEXITCODE -ne 0) { throw "Regression test failed: $name ($LASTEXITCODE)" }
    Write-Host "PASS: $name"
}

$keyboardTest = Join-Path $build 'LB303ParameterKeyboardTest.exe'
& $keyboardTest
if ($LASTEXITCODE -ne 0) { throw "Keyboard theme regression failed: $LASTEXITCODE" }

$shortcutsTest = Join-Path $build 'LB303ShortcutSettingsTest.exe'
& $shortcutsTest
if ($LASTEXITCODE -ne 0) { throw "Shortcut settings regression failed: $LASTEXITCODE" }

$midiCommandTest = Join-Path $build 'LB303MidiCommandRouterTest.exe'
& $midiCommandTest
if ($LASTEXITCODE -ne 0) { throw "MIDI command router regression failed: $LASTEXITCODE" }

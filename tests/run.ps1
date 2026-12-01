param([string]$Python = "python")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$toolRoot = & $Python -c "import pathlib, ziglang; print(pathlib.Path(ziglang.__file__).parent)"
if ($LASTEXITCODE -ne 0) { throw "Test compiler missing. Run: python -m pip install -r tests\requirements.txt" }
$output = Join-Path $root "build\tests"
New-Item -ItemType Directory -Force -Path $output | Out-Null
$zig = Join-Path $toolRoot "zig.exe"
& $zig c++ -std=c++17 -Wall -Wextra -Werror "-I$PSScriptRoot\stubs" "$PSScriptRoot\control.test.cpp" "$root\stupid_smart_dude\src\data\data.cpp" -o "$output\control-tests.exe"
if ($LASTEXITCODE -ne 0) { throw "Native test compilation failed" }
& "$output\control-tests.exe"
if ($LASTEXITCODE -ne 0) { throw "Native tests failed" }
& $zig c++ -std=c++17 -Wall -Wextra -Werror "-I$PSScriptRoot\motor-stubs" "$PSScriptRoot\motor.test.cpp" "$root\stupid_smart_dude\src\motor\motor.cpp" -o "$output\motor-tests.exe"
if ($LASTEXITCODE -ne 0) { throw "Motor test compilation failed" }
foreach ($scenario in @("normal", "outward-timeout", "return-timeout", "late-stop", "blocked-stop", "stale-callback", "create-failure", "attach-failure", "arm-failure", "pwm-failure", "stop-failure")) {
    & "$output\motor-tests.exe" $scenario
    if ($LASTEXITCODE -ne 0) { throw "Motor safety test failed: $scenario" }
}
$playwrightRoot = & $Python -c "import pathlib, playwright; print(pathlib.Path(playwright.__file__).parent / 'driver')"
if ($LASTEXITCODE -ne 0) { throw "Playwright missing. Install tests\requirements.txt." }
$env:PLAYWRIGHT_MODULE = Join-Path $playwrightRoot "package"
& (Join-Path $playwrightRoot "node.exe") --test "$PSScriptRoot\ui.test.cjs"
if ($LASTEXITCODE -ne 0) { throw "Browser tests failed" }

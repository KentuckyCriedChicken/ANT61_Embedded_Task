param(
    [switch]$SkipRegressions,
    [string]$ErrorHandlerRegressionScript = ""
)
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$stamp = Get-Date -Format "yyyyMMdd-HHmmss-fff"
$reports = Join-Path $repo "documentation/test_reports"
New-Item -ItemType Directory -Force -Path $reports | Out-Null
$report = Join-Path $reports "health_monitor_host_verification_$stamp.txt"
$build = Join-Path $env:TEMP "ant61-health-$stamp"
New-Item -ItemType Directory -Force -Path $build | Out-Null

function Log([string]$message) {
    $message | Tee-Object -FilePath $report -Append
}
function Run-Native([string]$program, [string[]]$arguments) {
    Log ("RUN " + $program + " " + ($arguments -join " "))
    # Capture stderr and stdout; native exit code, not stderr alone, is decisive.
    $prior = $ErrorActionPreference
    try {
        $ErrorActionPreference = "Continue"
        & $program @arguments 2>&1 | ForEach-Object { "$_" } |
            Tee-Object -FilePath $report -Append
        $code = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $prior
    }
    if ($code -ne 0) { throw "Native command failed (exit $code): $program" }
}

Push-Location $repo
try {
    $compiler = Join-Path $env:TEMP "llvm-mingw-20261215-ucrt-x86_64/bin/clang.exe"
    if (-not (Test-Path $compiler -PathType Leaf)) {
        $compiler = (Get-Command clang -CommandType Application -ErrorAction Stop).Source
    }
    Log "Health monitor host verification: $stamp"
    Run-Native $compiler @("--version")

    $common = @(
        "-std=c11", "-Wall", "-Wextra", "-Wconversion", "-Werror",
        "-Icomponents/health_monitor/include", "-Icomponents/error_handler/include",
        "-Icomponents/expression_parser/include", "-Icomponents/packet_handling/include"
    )
    $sources = @(
        "tests/test_health_monitor/test_health_monitor.c",
        "components/health_monitor/health_monitor.c",
        "components/error_handler/error_handler.c"
    )
    foreach ($source in $sources) {
        if (-not (Test-Path $source -PathType Leaf)) { throw "Missing source: $source" }
    }
    foreach ($mode in @("release", "san")) {
        $exe = Join-Path $build "health-$mode.exe"
        if ($mode -eq "release") {
            $flags = @("-O3", "-DNDEBUG")
        } else {
            $flags = @("-O1", "-g", "-fsanitize=address,undefined",
                       "-fno-sanitize-recover=all", "-fno-omit-frame-pointer")
        }
        Log "=== $mode ==="
        Run-Native $compiler ($common + $flags + $sources + @("-o", $exe))
        Run-Native $exe @()
        Log "PASS $mode"
    }
    Log "ALL HEALTH MONITOR HOST VERIFICATION PASSED"
    if ($SkipRegressions) {
        Log "REGRESSIONS SKIPPED BY REQUEST; module closure remains pending."
    } else {
        if (-not $ErrorHandlerRegressionScript) {
            $candidates = @(Get-ChildItem "tests/test_error_handler" -File -Filter "run*.ps1")
            if ($candidates.Count -ne 1) {
                throw "Expected one error-handler run*.ps1. Specify -ErrorHandlerRegressionScript with the actual existing runner path."
            }
            $ErrorHandlerRegressionScript = $candidates[0].FullName
        }
        $scripts = @(
            "tests/test_packets/run_final_host.ps1",
            "tests/test_parser/run_parser_integration_tests.ps1",
            $ErrorHandlerRegressionScript
        )
        foreach ($script in $scripts) {
            if (-not (Test-Path $script -PathType Leaf)) {
                throw "Regression runner not found: $script. Preserve the host result and rerun the actual existing regression manually."
            }
            $path = (Resolve-Path $script).Path
            Log "=== Frozen-module regression: $path ==="
            Run-Native "powershell.exe" @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $path)
            Log "PASS regression process: $path"
        }
        Log "ALL HOST AND REGRESSION VERIFICATION PASSED"
        Log "Review each regression runner's actual output for its own pass summary."
    }
} finally {
    Pop-Location
    Write-Host "Report: $report"
}

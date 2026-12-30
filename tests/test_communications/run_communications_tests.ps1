param([switch]$SkipRegressions)
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$stamp = Get-Date -Format "yyyyMMdd-HHmmss-fff"
$reports = Join-Path $repo "documentation/test_reports"
New-Item -ItemType Directory -Force -Path $reports | Out-Null
$report = Join-Path $reports "communications_host_verification_$stamp.txt"
$build = Join-Path $env:TEMP "ant61-comms-$stamp"
New-Item -ItemType Directory -Force -Path $build | Out-Null

function Log([string]$message) {
    $message | Tee-Object -FilePath $report -Append
}
function Run-Native([string]$program, [string[]]$arguments) {
    Log ("RUN " + $program + " " + ($arguments -join " "))
    $prior = $ErrorActionPreference
    try {
        $ErrorActionPreference = "Continue"
        & $program @arguments 2>&1 | ForEach-Object { "$_" } |
            Tee-Object -FilePath $report -Append
        $code = $LASTEXITCODE
    } finally { $ErrorActionPreference = $prior }
    if ($code -ne 0) { throw "Native command failed (exit $code): $program" }
}

Push-Location $repo
try {
    $llvmRoot = Join-Path $env:TEMP "llvm-mingw-20261215-ucrt-x86_64"
    $compiler = Join-Path $llvmRoot "bin/clang.exe"
    if (-not (Test-Path $compiler -PathType Leaf)) {
        $compiler = (Get-Command clang -CommandType Application -ErrorAction Stop).Source
    }
    $env:Path = "$(Split-Path -Parent $compiler);$env:Path"
    # Previous Windows sanitizer run failed with STATUS_DLL_NOT_FOUND.
    # Add the actual sanitizer DLL directories for this process and children.
    if (Test-Path $llvmRoot -PathType Container) {
        $dllDirs = @(Get-ChildItem $llvmRoot -Recurse -File -Filter "*asan*.dll" |
            Select-Object -ExpandProperty DirectoryName -Unique)
        foreach ($dir in $dllDirs) { $env:Path = "$dir;$env:Path" }
        Log "ASan DLL directories found: $($dllDirs.Count)"
    }
    Log "Communications host verification: $stamp"
    Run-Native $compiler @("--version")
    $common = @(
        "-std=c11", "-Wall", "-Wextra", "-Wconversion", "-Werror",
        "-Icomponents/communications_handling/include",
        "-Icomponents/health_monitor/include",
        "-Icomponents/error_handler/include",
        "-Icomponents/expression_parser/include",
        "-Icomponents/packet_handling/include",
        "-Icomponents/packet_handling"
    )
    $sources = @(
        "tests/test_communications/test_communications.c",
        "components/communications_handling/communications_handling.c",
        "components/health_monitor/health_monitor.c",
        "components/error_handler/error_handler.c",
        "components/packet_handling/packet_handling.c",
        "components/packet_handling/crc16.c",
        "components/packet_handling/cobs.c"
    )
    foreach ($source in $sources) {
        if (-not (Test-Path $source -PathType Leaf)) { throw "Missing production source: $source" }
    }
    foreach ($mode in @("release","san")) {
        $exe = Join-Path $build "comms-$mode.exe"
        if ($mode -eq "release") {
            $flags = @("-O3","-DNDEBUG")
        } else {
            $flags = @("-O1","-g","-fsanitize=address,undefined",
                       "-fno-sanitize-recover=all","-fno-omit-frame-pointer")
        }
        Log "=== $mode ==="
        Run-Native $compiler ($common + $flags + $sources + @("-o",$exe))
        Run-Native $exe @()
        Log "PASS $mode"
    }
    Log "ALL COMMUNICATIONS HOST VERIFICATION PASSED"
    if ($SkipRegressions) {
        Log "REGRESSIONS SKIPPED BY REQUEST; closure remains pending."
    } else {
        # The verified health runner includes all preceding frozen modules.
        $regression = "tests/test_health_monitor/run_health_monitor_tests.ps1"
        if (-not (Test-Path $regression -PathType Leaf)) {
            throw "Missing health regression runner: $regression"
        }
        $path = (Resolve-Path $regression).Path
        Log "=== All four frozen modules: $path ==="
        Run-Native "powershell.exe" @("-NoProfile","-ExecutionPolicy","Bypass","-File",$path)
        Log "PASS frozen-module regression process"
        Log "ALL HOST AND REGRESSION VERIFICATION PASSED"
        Log "Review each nested runner's pass summary; no target runtime was tested."
    }
} finally {
    Pop-Location
    Write-Host "Report: $report"
}

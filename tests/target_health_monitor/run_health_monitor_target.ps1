$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$dir = Join-Path $repo "documentation/test_reports"
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$stamp = Get-Date -Format "yyyyMMdd-HHmmss-fff"
$report = Join-Path $dir "health_monitor_target_report_$stamp.txt"

function Log([string]$message) {
    $message | Tee-Object -FilePath $report -Append
}
function Run-Idf([string[]]$arguments) {
    Log ("RUN idf.py " + ($arguments -join " "))
    $prior = $ErrorActionPreference
    try {
        $ErrorActionPreference = "Continue"
        & idf.py @arguments 2>&1 | ForEach-Object { "$_" } |
            Tee-Object -FilePath $report -Append
        $code = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $prior
    }
    if ($code -ne 0) { throw "idf.py failed (exit $code)" }
}

Push-Location $PSScriptRoot
$oldTarget = $env:IDF_TARGET
$oldUtf8 = $env:PYTHONUTF8
try {
    Get-Command idf.py -ErrorAction Stop | Out-Null
    $env:IDF_TARGET = "esp32s3"
    $env:PYTHONUTF8 = "1"
    [Console]::OutputEncoding = [System.Text.Encoding]::UTF8
    Log "Isolated target project: $(Get-Location)"
    Run-Idf @("--version")
    Run-Idf @("set-target", "esp32s3")
    $targetLine = Select-String -Path sdkconfig -Pattern '^CONFIG_IDF_TARGET="esp32s3"$'
    if (-not $targetLine) { throw "Wrong target: must be esp32s3." }
    Log $targetLine.Line
    Run-Idf @("build")
    Run-Idf @("size-components")
    Log "=== Health monitor compiler-generated stack frames ==="
    $files = @(Get-ChildItem build -Recurse -File -Filter "health_monitor.c.su")
    if ($files.Count -eq 0) { throw "No health_monitor.c.su stack report found." }
    foreach ($file in $files) {
        Log "===== $($file.Name) ====="
        Get-Content $file.FullName | Tee-Object -FilePath $report -Append
    }
    $map = @(Get-ChildItem build -File -Filter "ant61_target_health_monitor.map")
    if ($map.Count -ne 1) { throw "Expected isolated target link map not found." }
    Log "=== Linked health symbols (map excerpts) ==="
    $symbols = @("health_init", "health_record_event", "health_snapshot")
    foreach ($symbol in $symbols) {
        $matches = @(Select-String -Path $map[0].FullName -Pattern "\b$symbol\b")
        if ($matches.Count -eq 0) { throw "Missing map symbol: $symbol" }
        $matches | ForEach-Object { $_.Line } | Tee-Object -FilePath $report -Append
    }
    Log "PASS ESP32-S3 ISOLATED BUILD AND STATIC RESOURCE COLLECTION"
    Log "NOT RUN: target smoke test, actual task stack, hardware, RTOS queue, UART."
} finally {
    $env:IDF_TARGET = $oldTarget
    $env:PYTHONUTF8 = $oldUtf8
    Pop-Location
    Write-Host "Report: $report"
}

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$dir = Join-Path $repo "documentation/test_reports"
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$stamp = Get-Date -Format "yyyyMMdd-HHmmss-fff"
$report = Join-Path $dir "communications_target_report_$stamp.txt"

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
    } finally { $ErrorActionPreference = $prior }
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
    chcp 65001 | Out-Null
    Log "Isolated target project: $(Get-Location)"
    Run-Idf @("--version")
    Run-Idf @("set-target","esp32s3")
    $targetLine = Select-String -Path sdkconfig -Pattern '^CONFIG_IDF_TARGET="esp32s3"$'
    if (-not $targetLine) { throw "Wrong target: must be esp32s3." }
    Log $targetLine.Line
    Run-Idf @("build")
    Run-Idf @("size-components")

    Log "=== Communications compiler-generated stack frames ==="
    $files = @(Get-ChildItem build -Recurse -File -Filter "communications_handling.c.su")
    if ($files.Count -eq 0) { throw "No communications_handling.c.su stack report found." }
    foreach ($file in $files) {
        Log "===== $($file.Name) ====="
        Get-Content $file.FullName | Tee-Object -FilePath $report -Append
    }
    $map = @(Get-ChildItem build -File -Filter "ant61_target_communications.map")
    if ($map.Count -ne 1) { throw "Expected isolated target link map not found." }
    Log "=== Linked public symbols (map excerpts) ==="
    $symbols = @(
        "comms_init","comms_tick","comms_receive","comms_take_tx",
        "comms_tx_complete","comms_transport_fault","comms_a_start_session","comms_a_submit",
        "comms_a_take_outcome","comms_b_take_job","comms_b_return_job","comms_b_complete_eval",
        "comms_result_value"
    )
    foreach ($symbol in $symbols) {
        $matches = @(Select-String -Path $map[0].FullName -Pattern "\b$symbol\b")
        if ($matches.Count -eq 0) { throw "Missing map symbol: $symbol" }
        $matches | ForEach-Object { $_.Line } | Tee-Object -FilePath $report -Append
    }
    Log "PASS ESP32-S3 ISOLATED BUILD AND STATIC RESOURCE COLLECTION"
    Log "NOT RUN: target smoke runtime, actual task stack, UART, RTOS queues or physical hardware."
} finally {
    $env:IDF_TARGET = $oldTarget
    $env:PYTHONUTF8 = $oldUtf8
    Pop-Location
    Write-Host "Report: $report"
}

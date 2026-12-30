$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$env:Path = "$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\ninja\1.12.1;$env:Path"
$logs = Join-Path $root ('documentation/test_reports/host-evidence-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Path $logs | Out-Null
Write-Host "Evidence directory: $logs"

function Invoke-LoggedCommand([string]$label, [string]$program, [string[]]$arguments) {
    $log = Join-Path $logs "$label.txt"
    "# $program $arguments" | Out-File $log -Encoding utf8
    $ErrorActionPreference = 'Continue'
    & $program @arguments 2>&1 | ForEach-Object { "$_" } | Tee-Object -Variable captured
    $code = $LASTEXITCODE
    $captured | Out-File $log -Encoding utf8 -Append
    "Exit code: $code" | Out-File $log -Encoding utf8 -Append
    if ($code -ne 0) { throw "$label failed. See $log" }
}
foreach ($mode in 'release','san') {
    $dir = "$env:TEMP\ant61-final-$mode"
    $flags = if ($mode -eq 'san') {'-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer'} else {''}
    Invoke-LoggedCommand "$mode-configure" cmake @('-S', "$root/tests/test_packets", '-B', $dir, '-G', 'Ninja', '-DCMAKE_C_COMPILER=clang', '-DCMAKE_BUILD_TYPE=Release', "-DCMAKE_C_FLAGS=$flags")
    Invoke-LoggedCommand "$mode-build" cmake @('--build', $dir)
    Invoke-LoggedCommand "$mode-tests" ctest @('--test-dir', $dir, '-V', '--no-tests=error')
}
Invoke-LoggedCommand 'release-benchmark' "$env:TEMP\ant61-final-release\benchmark_packet_handling.exe" @()
Write-Host "Completed. Evidence directory: $logs"

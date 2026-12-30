$ErrorActionPreference = "Stop"

$root = (Resolve-Path (
    Join-Path $PSScriptRoot "..\.."
)).Path

$compiler = Join-Path $env:TEMP `
    "llvm-mingw-20261215-ucrt-x86_64\bin\clang.exe"

if (-not (Test-Path $compiler)) {
    throw "LLVM-MinGW compiler not found: $compiler"
}

$build = Join-Path $PSScriptRoot "build"

New-Item -ItemType Directory `
    -Path $build -Force | Out-Null

$report = Join-Path $build `
    "error_handler_verification.txt"

Start-Transcript -Path $report -Force

try {

    Write-Host "`nCOMPILER VERSION"
    & $compiler --version

    $common = @(
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-Wpedantic",

        "-I$root\components\error_handler\include",
        "-I$root\components\expression_parser\include",
        "-I$root\components\packet_handling\include",

        "$root\components\error_handler\error_handler.c",
        "$PSScriptRoot\test_error_handler.c"
    )

    $release = Join-Path $build `
        "error_handler_release.exe"

    Write-Host "`nRELEASE BUILD"

    & $compiler @common "-O2" "-o" $release

    if ($LASTEXITCODE -ne 0) {
        throw "Release compilation failed."
    }

    & $release

    if ($LASTEXITCODE -ne 0) {
        throw "Release tests failed."
    }

    $sanitizer = Join-Path $build `
        "error_handler_sanitizer.exe"

    Write-Host "`nSANITIZER BUILD"

    & $compiler @common `
        "-O1" `
        "-g" `
        "-fsanitize=address,undefined" `
        "-fno-omit-frame-pointer" `
        "-fno-sanitize-recover=all" `
        "-o" $sanitizer

    if ($LASTEXITCODE -ne 0) {
        throw "Sanitizer compilation failed."
    }

    & $sanitizer

    if ($LASTEXITCODE -ne 0) {
        throw "Sanitizer tests failed."
    }

    Write-Host "`nALL HOST VERIFICATION PASSED" `
        -ForegroundColor Green

}
finally {
    Stop-Transcript
}
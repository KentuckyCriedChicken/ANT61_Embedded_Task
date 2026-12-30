$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$toolchain = "$env:TEMP\llvm-mingw-20261215-ucrt-x86_64"
$env:Path = "$toolchain\bin;$env:Path"
$compiler = "$toolchain\bin\clang.exe"
$build = Join-Path $env:TEMP 'ant61-evaluator'
$evidence = Join-Path $root ('documentation/test_reports/evaluator-evidence-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Force $build,$evidence | Out-Null
Start-Transcript -Path (Join-Path $evidence 'verification.txt') | Out-Null
Push-Location $root
try {
    & $compiler --version
    if ($LASTEXITCODE) { throw 'Compiler unavailable' }
    python --version
    if ($LASTEXITCODE) { throw 'Python unavailable' }
    $common = @('-std=c11','-Wall','-Wextra','-Wconversion','-Werror','-Icomponents/expression_parser/include','-Icomponents/expression_parser')
    foreach ($mode in 'release','san') {
        $flags = if ($mode -eq 'release') { '-O3','-DNDEBUG' } else { '-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer' }
        $exe = Join-Path $build "evaluator-$mode.exe"
        Write-Host "$mode $common $flags"
        & $compiler @common @flags components/expression_parser/postfix_evaluator.c tests/test_parser/test_postfix_evaluator.c -o $exe
        if ($LASTEXITCODE) { throw "$mode compilation failed" }
        & $exe
        if ($LASTEXITCODE) { throw "$mode directed tests failed" }
        python -B tests/test_parser/test_postfix_evaluator_reference.py $exe
        if ($LASTEXITCODE) { throw "$mode numerical reference failed" }
    }
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\test_parser\run_shunting_yard_tests.ps1
    if ($LASTEXITCODE) { throw 'Shunting Yard regression runner failed' }
    Write-Host "ALL POSTFIX EVALUATOR CHECKS PASSED. Evidence: $evidence"
} finally {
    Pop-Location
    Stop-Transcript | Out-Null
}

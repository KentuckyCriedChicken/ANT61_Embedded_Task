$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$toolchain = "$env:TEMP\llvm-mingw-20261215-ucrt-x86_64"
$env:Path = "$toolchain\bin;$env:Path"
$compiler = "$toolchain\bin\clang.exe"
$build = Join-Path $env:TEMP 'ant61-parser-integration'
$evidence = Join-Path $root ('documentation/test_reports/parser-integration-evidence-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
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
        $exe = Join-Path $build "parser-integration-$mode.exe"
        Write-Host "$mode $common $flags"
        & $compiler @common @flags components/expression_parser/expression_parser.c components/expression_parser/tokenizer.c components/expression_parser/shunting_yard.c components/expression_parser/postfix_evaluator.c tests/test_parser/test_parser_integration.c -o $exe
        if ($LASTEXITCODE) { throw "$mode compilation failed" }
        & $exe
        if ($LASTEXITCODE) { throw "$mode directed tests failed" }
        python -B tests/test_parser/test_parser_integration_reference.py $exe
        if ($LASTEXITCODE) { throw "$mode numerical reference failed" }
    }
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\test_parser\run_postfix_evaluator_tests.ps1
    if ($LASTEXITCODE) { throw 'Postfix evaluator regression runner failed' }
    Write-Host "ALL PARSER INTEGRATION CHECKS PASSED. Evidence: $evidence"
} finally {
    Pop-Location
    Stop-Transcript | Out-Null
}

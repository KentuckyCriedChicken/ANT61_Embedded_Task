$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$env:Path = "$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin;$env:Path"
$compiler = "$env:TEMP\llvm-mingw-20261215-ucrt-x86_64\bin\clang.exe"
$evidence = Join-Path $root ("documentation/test_reports/tokenizer-evidence-" + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$build = Join-Path $env:TEMP 'ant61-tokenizer'
New-Item -ItemType Directory -Force $build, $evidence | Out-Null
Start-Transcript -Path (Join-Path $evidence 'verification.txt') | Out-Null
Push-Location $root
try {
    & $compiler --version | Out-Host
    if ($LASTEXITCODE) { throw 'Compiler version check failed' }
    $common = @('-std=c11','-Wall','-Wextra','-Wconversion','-Werror',
        '-Icomponents/expression_parser/include','-Icomponents/expression_parser')
    foreach ($mode in 'release','san') {
        $flags = if ($mode -eq 'release') { '-O3','-DNDEBUG' } else {
            '-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer'
        }
        $exe = Join-Path $build "tokenizer-$mode.exe"
        Write-Output "$mode flags: $common $flags"
        & $compiler @common @flags components/expression_parser/tokenizer.c tests/test_parser/test_tokenizer.c -o $exe | Out-Host
        if ($LASTEXITCODE) { throw "$mode compilation failed" }
        & $exe | Out-Host
        if ($LASTEXITCODE) { throw "$mode directed tests failed" }
        python -B tests/test_parser/test_tokenizer_reference.py $exe | Out-Host
        if ($LASTEXITCODE) { throw "$mode numerical tests failed" }
        $interface = Join-Path $build "interface-$mode.exe"
        & $compiler @common @flags tests/test_parser/test_parser_interfaces.c -o $interface | Out-Host
        if ($LASTEXITCODE) { throw "$mode interface compilation failed" }
        & $interface | Out-Host
        if ($LASTEXITCODE) { throw "$mode interface regression failed" }
    }
    $exe = Join-Path $build 'tokenizer-release.exe'
    foreach ($literal in '4.25','.5','5.','0.1') {
        Write-Output "Demo: $literal"
        & $exe --number $literal | Out-Host
        if ($LASTEXITCODE) { throw 'Valid demo rejected' }
    }
    Write-Output 'Demo: 1.2.3 (expected exit 1)'
    & $exe --number '1.2.3' | Out-Host
    if ($LASTEXITCODE -ne 1) { throw 'Invalid demo did not return 1' }
    Write-Output "PASS: Release and sanitizer directed, numerical and interface tests. Evidence: $evidence"
} finally {
    Pop-Location
    Stop-Transcript | Out-Null
}

# Step 3.2.3D/E: Run from any directory. No firmware changes.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Set-Location $root

$oldPath = $env:Path
$preferred = Join-Path $env:TEMP 'llvm-mingw-20261215-ucrt-x86_64\bin\clang.exe'
if (Test-Path $preferred) {
    $clang = $preferred
} else {
    $cmd = Get-Command clang.exe -ErrorAction SilentlyContinue
    if (-not $cmd) { throw 'Host Clang not found. Restore LLVM-MinGW or add clang.exe to PATH.' }
    $clang = $cmd.Source
}
$env:Path = "$(Split-Path -Parent $clang);$env:Path"

$pyPrefix = @()
$py = Get-Command python.exe -ErrorAction SilentlyContinue
if (-not $py) {
    $py = Get-Command py.exe -ErrorAction SilentlyContinue
    $pyPrefix = @('-3')
}
if (-not $py) { throw 'Python 3 is required.' }

$src = Join-Path $root 'components\expression_parser'
$test = Join-Path $root 'tests\test_parser'
$basic = Join-Path $test 'test_shunting_yard.c'
$extended = Join-Path $test 'test_shunting_yard_extended.c'
$reference = Join-Path $test 'test_shunting_yard_reference.py'
$regressions = Join-Path $test 'run_tokenizer_tests.ps1'
$converter = Join-Path $src 'shunting_yard.c'
$tokenizer = Join-Path $src 'tokenizer.c'
foreach ($file in @($basic, $extended, $reference, $regressions, $converter, $tokenizer)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing required file: $file" }
}
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$build = Join-Path $env:TEMP "ant61-shunting-yard-$stamp"
$evidence = Join-Path $root "documentation\test_reports\shunting-yard-evidence-$stamp"
New-Item -ItemType Directory -Path $build, $evidence -Force | Out-Null

function Check-Exit([string]$description) {
    if ($LASTEXITCODE -ne 0) { throw "$description failed (exit $LASTEXITCODE)." }
}

$common = @('-std=c11', '-Wall', '-Wextra', '-Wconversion', '-Werror',
            '-I', (Join-Path $src 'include'), '-I', $src)

Start-Transcript -Path (Join-Path $evidence 'verification.txt') | Out-Null
try {
    & $clang --version
    Check-Exit 'Compiler check'
    & $py.Source @pyPrefix --version
    Check-Exit 'Python check'

    foreach ($mode in @('release', 'san')) {
        Write-Host "=== Shunting Yard $mode ==="
        $flags = @('-O3', '-DNDEBUG')
        if ($mode -eq 'san') {
            $flags = @('-O1', '-g', '-fsanitize=address,undefined',
                '-fno-sanitize-recover=all', '-fno-omit-frame-pointer')
        }
        $basicExe = Join-Path $build "basic-$mode.exe"
        $extendedExe = Join-Path $build "extended-$mode.exe"

        & $clang @common @flags $converter $basic -o $basicExe
        Check-Exit "$mode basic compilation"
        & $basicExe
        Check-Exit "$mode original directed tests"

        & $clang @common @flags $converter $tokenizer $extended -o $extendedExe
        Check-Exit "$mode extended compilation"
        & $extendedExe
        Check-Exit "$mode extended directed tests"
        & $py.Source @pyPrefix $reference $extendedExe
        Check-Exit "$mode independent Python reference"
    }

    Write-Host '=== Existing tokenizer/interface regressions ==='
    # Separate process so an exit in the existing runner cannot terminate this one.
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $regressions
    Check-Exit 'Tokenizer/interface regression runner'

    Write-Host 'ALL SHUNTING YARD CHECKS PASSED'
    Write-Host "Evidence: $evidence"
} finally {
    Stop-Transcript | Out-Null
    $env:Path = $oldPath
}

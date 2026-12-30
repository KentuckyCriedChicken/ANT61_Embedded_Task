# ANT61 Step 3.2.3D/E — consolidated verification

## Installation

Extract this archive into the root of the ANT61 repository so the three new
files land in the existing tests/test_parser directory. Do not replace the
existing test_shunting_yard.c, run_tokenizer_tests.ps1, or production sources.

From the repository root in VS Code PowerShell:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tests\test_parser\run_shunting_yard_tests.ps1
```

The script uses the known LLVM-MinGW installation in TEMP when available,
otherwise clang.exe on PATH. Python 3 is required. It builds in a unique
temporary directory and records a transcript under documentation/test_reports.

## Expected acceptance

For each of Release and ASan/UBSan:

- Original ten directed Shunting Yard tests pass.
- 63 extended C tests pass: 30 conversion/order, 12 structural errors,
  15 boundary/capacity, and 6 interface/recovery.
- 300 independent Python AST comparisons pass, including exact postfix order,
  original source positions and numeric token values.
- No sanitizer diagnostics or buffer guard violations.

The existing tokenizer/interface regression runner must also succeed.
Check its printed results. The overall runner must report
ALL SHUNTING YARD CHECKS PASSED. If any check fails, retain the exact output
and review it; do not weaken expected results to force a pass.

The fixture notation P/N means unary plus/minus; S represents sqrt and
occupies four source bytes. Tests do not evaluate expressions; division by
zero and sqrt of a negative number are deliberately valid conversions.
The postfix evaluator will handle mathematical errors later.

## Scope and evidence

No production source is modified. The extended directed test harness uses
direct infix token fixtures; the Python bridge additionally exercises the
actual tokenizer and converter together. Python's AST and postorder traversal
serve as an independent reference, not another Shunting Yard implementation.

The bundle was syntax-checked against the known interface and its 30 explicit
postfix fixtures and 300-expression Python reference corpus were checked.
The actual repository was not available to execute here; actual Windows
Release, sanitizer and regression results remain to be recorded by the user.
Target compilation, runtime, performance and final requirements traceability
are deferred to expression-parser module closure as approved.

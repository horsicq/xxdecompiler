# Python 2.7 fixtures

These are original MIT compile-only sources. They are outside `fixtures/src`,
so the existing 3.x fixture inventory and `make_fixtures.py --check` are unchanged.
No fixture or emitted source is ever imported or executed.

| Group | Sources / checks |
|---|---|
| Literals, marshal, future flags | `literals.py`, `future_all.py`, `future_division.py`, `future_unicode.py`, `positions.py`, `extended_arg.py` |
| Expressions and straight-line statements | `expressions.py`, `statements.py` |
| Branches, loops and inline list comprehensions | `control.py` |
| Exceptions and with | `exceptions.py` |
| Classes, closures, signatures and generators | `definitions.py` |
| Comparator mutations | `comparator_cases.py` and `../test_compare_code.py` |

`positions.py` has a 300-line gap. `extended_arg.py` is original deterministic
stress data with 65,540 distinct names/constants, exercising real three-byte
EXTENDED_ARG prefixes. A Python 2 long suffix applies to a numeric literal,
not an expression: the large literal uses hexadecimal plus L. Python 2.7
forbids continue inside finally; legal protected continues and finally exits
are represented separately.

Run the configured 2.7 interpreter with -E -s -B:

```text
make_fixtures.py
make_fixtures.py --check
make_fixtures.py --check --console <CXDecompiler> --work <lane-work>
make_fixtures.py --console <CXDecompiler> --work <lane-work> --update-snapshots
test_compare_code.py --work-dir <lane-work>
test_py27_print.py --driver <xxdecompiler_python_py27_printer> --work <lane-work>
```

The 2.7 entry point delegates to `make_py27_fixtures.py`. The manifest seals
sources, eight-byte deterministic pycs and explicit compiler settings.
Snapshots retain native unit outcomes and emitted text. This pre-K25 snapshot
rejects 2.7 input before recovery; its expected JSON records `unsupported_input`,
with no invented fallback or verification credit. After merging recovery,
review and regenerate these new snapshots for the intentional gains.

Literal/helper proofs run without recovery: the C printer emits syntax,
CPython recompiles it and the same oracle compares types/bits or whole code.
The private corpus gate accepts only explicit native outcomes for output,
counts every emitted-source compilation failure, mismatch, crash and timeout,
and records policy refusals separately from fallback code objects.

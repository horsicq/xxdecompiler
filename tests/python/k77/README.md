# K77 fixtures: suspension below shared cleanups, regions around complete protected statements

Copyright (c) 2026 hors<horsicq@gmail.com>
SPDX-License-Identifier: MIT

Original MIT sources. Each defines one function `f`. Nothing in this directory is imported or executed:
`test_k77.py` compiles the sources with the matching interpreter, requires a complete recovery that the unchanged
strict comparator verifies, compares the snapshots under `expected/py36`, `expected/py37` and `expected/py38`, and
then changes one fact of the compiled function at a time. Every edit must be refused or verify strictly; the edits
marked required in the test must be refused.

## `suspended/` (CPython 3.6, 3.7, 3.8)

| Source | Shape |
|---|---|
| `with_yield.py`, `with_as_yield.py`, `with_yield_from.py` | `yield` / `yield from` inside a `with` body |
| `finally_yield.py` | `yield` inside the body of `try/finally` |
| `nested.py` | `try/finally` inside `with`, suspensions in both |
| `with_handler.py` | `try/except` inside `with`, suspensions in body and handler |
| `await_body.py`, `await_cleanup.py` | `await` inside the body of `try/finally` and inside the `finally` suite |
| `async_produce.py` | asynchronous generator: `yield` and `await` below `try/finally` |
| `loop_with.py`, `loop_finally.py` | the statement inside a `for` loop |

## `sources/` (CPython 3.6, 3.7)

| Source | Shape |
|---|---|
| `if_try.py`, `if_try_return.py` | the last statement of a loop body is an `if` holding a `try` statement; test and exits threaded to the header |
| `with_loop_test.py`, `with_loop_return.py` | the same test in a loop inside a `with` body (generator; terminal suite) |
| `for_handler_pass.py`, `for_handler_continue.py`, `for_two_handlers.py` | `for` loop whose normal paths return; only handlers lead back to `FOR_ITER` |
| `forever_in_try.py`, `forever_break_handler.py`, `forever_continue_handler.py`, `forever_with_break.py`, `forever_nested.py` | constant-test loops in protected code |
| `finally_try.py`, `finally_try_bound.py` | `try/except` inside a `finally` suite |

Regenerate only these snapshots with the matching interpreter:

```text
python -I -B tests/python/test_k77.py --driver <source-driver> --work <scratch> --update-snapshots
```

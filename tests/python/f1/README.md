# F1 compile-only fixtures

These are original MIT sources. They are compiled and compared, never executed.

- `latch_try.py`, `latch_shapes.py`: loop bodies that end with an explicit
  `continue` behind try, with, if/else, match and nested loops, and the same
  bodies without it.
- `finally_marker.py`: a `pass` or `continue` that ends a try/finally body.
- `closure_call.py`: calls whose only argument is a closure lambda.
- `controls.py`: loop ends without an explicit `continue`.
- `fused_marker.py`: try/except statements fused with their finally, a `pass`
  behind an inner try, and 3.10 joins that one or two jumps enter.

`test_f1.py` also reads the unedited `k82/sources/threaded_try.py`.
`expected/<release>/` holds the printed modules and `cases.json` (status and
first refusal reason of every function, counts per status and reason of the
one-fact edits); regenerate with `test_f1.py --update-snapshots`.

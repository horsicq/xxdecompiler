# K78 compile-only fixtures

These are original MIT sources. They are compiled and compared, never executed.

- `cleanup_finally.py`, `cleanup_with.py`, `cleanup_binding.py`: generated
  cleanup-constant allocation in module scope.
- `loop_headers.py`: protected constant-loop header, bare tested-while handler,
  and an existing bare for-tail control.
- `protected_else.py`: paired loop exhaustion and source else boundary.
- `bare_terminals.py`: returning and continuing bare handlers, 3.6/3.7 only.

`test_k78.py` checks complete strict recovery and 17 independent new snapshots
on 3.6-3.8, plus 93 bytecode/metadata refusals, three small-budget controls and
44 physical-line boundary cases. There are 157 permanent cases in total.
It also retains the wider R6 bank's raw-pop, deleted-end, literal-test,
missing-latch and jump-spelling witnesses as required refusals.

Two additional snapshots under `compat/py36` and `compat/py37` retain the
verified module gain of the existing detached-definition protocol fixture.
The older snapshots remain byte-identical and the project registry pins the
new replacements.

From the repository test directory, using the matching interpreter:

```text
python -I -B test_k78.py --driver <source-driver> --work <scratch>
```

Use `--update-snapshots` only for an intentional verified presentation change.
The task receipts also run K66 and R6 over these seeds, including R6 whole
modules for the allocation fixtures, and K76's fact list with a legacy writer.
R6's module mode includes K66's unchanged mutation generator, covering module
seeds that K66's function extractor skips.

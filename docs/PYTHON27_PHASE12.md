# CPython 2.7 input and straight-line source

CPython 2.7 is admitted by the input adapter and the strict typed reader.
Other Python 2 releases, Python 3.0 through 3.5, Python 1 and PyPy keep their
existing unsupported policies. SOURCE still requires a module root.

The release-local implementation is `src/xxdecompiler_python_py27_source.c`.
It uses immutable xxbyte code views, byte-indexed instruction boundaries,
one- and three-byte instructions, and the decoder's full 16-bit-prefix
arguments. It does not enter the wordcode recovery passes. The existing
3.6 through 3.14 recovery, printers and comparators are unchanged.

Supported straight-line forms include positional and keyword calls, `*` and
`**` calls, dictionary literals with value-before-key evaluation, all four
specialized slice forms and their stores/deletes, augmented targets with
identity-proven permutations, backquotes, classic division, print statements
including redirection and trailing commas, exec statements, three-argument
raise, imports, ordinary function creation/defaults and basic classes.
Unsupported bodies retain a named reason and annotated disassembly. Fallback
statements use `pass`, which parses under 2.7. Independent bodies can be
printed inside a marked opaque parent; only printed bodies receive structured
credit. A partial module never receives complete-module credit.

The adapter verifies name-table order and the retained `None` name from 2.7's
peephole optimization. It checks retained tuple constants, stack identities,
and the duplication/rotation protocols used by its source templates. Unknown
constant history and unclaimed permutations fall back. The default work cap
is 8,388,608 units, the arena cap is 128 MiB, and the per-body bytecode cap is
262,144 bytes. Recursive recovery/printing is capped, and the existing unit
output and reader limits remain in force.

## Peephole history and line layout

CPython 2.7 runs its peephole pass only when the pre-optimization `co_lnotab`
contains no 255 byte and the code is at most 32,700 bytes. The pass turns
`None` names into constants, folds constant tuples (including empty class
bases), constant unary/binary operations and complex additions. Whether a
recompiled body is optimized therefore depends on the emitted line layout.

For every structured body the adapter:

- records the instruction where each printed statement starts (the
  compiler's line-table entry) and the printed line of that statement;
- converts that start to a pre-optimization byte offset by expanding every
  printed tuple display and complex constant (`constant_bytes`);
- computes whether the emitted line table contains a 255 byte (a line or
  byte delta of 255 or more), and compares it with the original
  (`unoptimized` is set when the original holds a 255 byte or exceeds 32,700
  bytes);
- only bodies that print a peephole-sensitive form need to agree. When the
  original skipped the pass and the output would not, the body is printed
  again with 255 padding lines before its first (module: second) line-table
  entry. When the output would skip the pass and the original did not, the
  body is printed again with nested fallback disassembly omitted (`compact`);
  otherwise the body falls back with reason "2.7 peephole history (line
  table) is not reproducible by source layout".

`co_stacksize` is computed before the pass, so the adapter also requires the
pre-optimization depth of the printed source (tuple displays expanded) to
equal `co_stacksize`. A folded expression such as `1.0 / 3.0` inside a tuple
is refused with "2.7 stack depth history differs from printable source".
A minus applied to a constant is printed as `-(c)` so that the 2.7 parser
does not fold it into a negative literal.

Module and class docstrings are printed before `global` declarations, and
constant class bases are treated as peephole-folded tuples for pool order.

## Literal handoff to K26

The private entry point is:

```c
bool py27_print_literal(py_source *, xdc_writer *,
                        xxbyte_python_object, unsigned depth);
```

The bridge supplies the immutable file, arena, active code view, unit options
and print-work budget. The helper updates its writer, arena and remaining
budget; it does not publish code outcomes. K26 can replace or forward this
helper without changing recovery. The minimal implementation is in
`src/xxdecompiler_python_py27_literal.c`. It prints explicit `b` and `u`
prefixes and an `L` suffix for every LONG object, including values that fit
in int64. These spellings preserve type under `unicode_literals`. Bool
constants have no proven ordinary 2.7 literal here; `True` and `False` are
assignable names, so such constants fall back.

The compile-only straight-line gate uses the maintained in-tree strict
`tests/python/compare_code.py`, shared with the other supported releases.
No external oracle directory is needed after the K25/K26 integration:

- `XXDECOMPILER_PYTHON27`: optional matching interpreter executable.
- `XXDECOMPILER_PYTHON27_HARNESS`: accepted as a legacy compatibility cache
  argument; the test no longer loads an oracle or worker from it.

The test invokes Python 2 with `-E -s -B`, never `-I`. It compiles original
probes and emitted output, and compares code objects without executing either.

## xxbyte stack facts

`xxbyte_python_stack_effect` accepts 2.7 base opcodes. `END_FINALLY` and
`WITH_CLEANUP` return `XXBYTE_STATUS_UNSUPPORTED_FORMAT` because a single
effect without the block-stack state would be false. The additive public
`xxbyte_python_py27_cleanup_effect` accepts an explicit NONE, WHY, WHY_VALUE
or EXCEPTION layout and the suppression outcome. It reports the raw value
stack change and minimum depth. Unwinding the block stack remains the caller's
responsibility. Existing stack-info structures and existing function signatures
do not change.

## Later phases

Unoptimized originals that load `None` by name (LOAD_NAME/LOAD_GLOBAL None)
are refused; long single-line statements whose unfolded displays exceed 255
bytes in an optimized original are refused (a multi-line display layout could
recover them). Branch/loop reduction, inlined comprehensions, exception regions, `with`,
closures, tuple parameters, generators and more general creation histories
remain named fallbacks. Detached code selections currently use a marked
disassembly fallback; module output supplies recovered creation sites. Connect
K26's full literal helpers and comparator after merge, retaining the strict
per-object and complete-module accounting.

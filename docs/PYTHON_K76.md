# Python 3.10-3.14: handler layout around ordinary control flow

K76 adds one layout model and five proofs built on it. The implementation is
`src/xxdecompiler_python_k76.c`; the hooks in existing files are one line each
and are listed at the end. No public API, console option, raw output or
`py_code` field changed.

> Final state: K76 ships refusals only. `py_k76_adjacent_handlers` and
> `py_k76_loop_markers`, described below, were removed after the edit sweeps
> (edited copies of the functions they recovered were accepted). The 3.12
> rule "a pass directly behind the END_FOR that ends a protected suite is
> the suite's marker" stays in `py_k76_pass_markers`.

## The layout model

The 3.10-3.14 compilers emit the blocks of

    try: B
    except ...: H
    else: E
    C

in the order B, E, handler dispatch, H, C. Three facts follow.

1. **Handler blocks keep emission order.** Blocks that are reached only
   through the exception table (the dispatch block of a try, the cleanup
   block of an inlined comprehension) keep their relative emission order in
   the final layout, also when 3.12 and later move them behind the ordinary
   code. A block owned by E lies before the dispatch block of its try; a
   block owned by C lies behind it.
2. **A protected suite ends with a marker.** The POP_BLOCK that ends B
   becomes a NOP. It survives when B (or E, for the jump over the handlers)
   ends at a block boundary such as a loop end or a branch join and the next
   instruction is on another line. The marker carries a line of the suite it
   ends. A source `pass` written behind that suite carries a later line.
3. **Out-of-line blocks are entered backward only from themselves.** Ordinary
   code leaves a loop forward. The only backward exit of a loop comes from a
   loop that itself lies in an out-of-line handler block.

When every handler leaves the frame or the loop, E and C compile to the same
ordinary instructions and to the same exception-table rows. K61's table proof
cannot tell them apart; facts 1 and 2 can. Before K76 the tree accepted these
inputs with a strict instruction mismatch (they are fixtures now):

| Input | Release | Recovered before | Difference |
|---|---|---|---|
| else suite holding an inlined comprehension | 3.12, 3.13 | continuation after the try | cleanup block order |
| protected suite ending with a `for`, followed by a statement | 3.12 | `pass` for the marker | one NOP more |
| else suite continuing behind an inner loop (reachable only with the wider adjacency admission) | 3.12 | else split behind the loop | one NOP more |
| latch or continue of `while True:` retargeted to a statement in front of the loop (hand-edited input) | 3.12, 3.13 | `break` or an implicit latch | other control flow |

## Proofs

### `py_k76_block_order` (3.11-3.14)

Walks the recovered tree in emission order (protected suite, else suite,
dispatch, handler suites, then the following statements) and requires the
recorded dispatch block of every plain try statement and the cleanup block of
every recorded inlined comprehension to lie at strictly increasing instruction
positions. Comprehension blocks of one statement header are only ordered as a
group. Finally, with, `except*` and `match` have other emission rules: their
own blocks are not ordered. `match`/`case` suites are walked like any other
suite; finally and `except*` subtrees are skipped (I11b: their inner try
statements are not ordered by this proof; see `PYTHON_I11b.md`).
A violation is the refusal "exception handler block precedes an earlier source
block: else suite or continuation ownership is not proven".

The proof reads K61's region records through two read-only accessors in
`xxdecompiler_python_table_proof.c` (`py_table_statement_try`,
`py_table_comprehension_handler`). It runs directly after K61's tree proof.

### `py_k76_pass_markers` (3.11-3.14)

For every recovered plain try statement whose else suite starts with `pass`,
or which is directly followed by `pass`, every NOP owned by that pass and
placed before the dispatch block needs a known line greater than every known
line of the instructions it is written behind: the protected range and the
handler blocks, and for a pass behind the whole statement also the ordinary
instructions between the protected range and the NOP. Otherwise: "try-end
line marker would be respelled as a source pass". An input without a readable
line table is refused in that situation. A NOP behind inline handlers (3.11)
is the join of the statement; a marker found there belongs to an enclosing
construct, merges with a pass on recompilation and is not judged.

For 3.12 the same pass also refuses a try statement with an else suite that
ends with a `for` or `while` and is followed by another statement: such an
else suite keeps its end marker, and without the marker the recovered
boundary between else suite and continuation is not the compiler's ("try
statement ends with a loop but has no try-end line marker before its
continuation").

### `py_k76_loop_markers` (3.12)

Removes the pass that region recovery produced for the marker behind a
protected suite ending with a `for` loop, and attributes the NOP to the try.
All of these facts are required, otherwise nothing changes and the later
marker proof decides: plain try with handlers, no finally; the suite's last
statement is a `for` without else; the pass owns exactly one instruction; it
is a raw zero-operand NOP at the recorded protected end; the previous
instruction is the raw END_FOR; no exception entry covers or targets the NOP;
no jump targets it. When these structural facts hold, the line evidence must
hold too (the NOP carries the known line of END_FOR, the next instruction
another known line); a marker with other line evidence is refused ("3.12
try-end marker behind a for loop has inconsistent line evidence"), because a
loop-ended suite emits its own marker whatever the input's line table says.

### `py_k76_adjacent_handlers` (3.12, 3.13)

`py_compose_try_bounds` treated handlers as out-of-line only when the dispatch
block started beyond the enclosing loop range. A try inside a loop that is the
last ordinary code of the frame (`while True:` with handlers that leave) has
its dispatch block exactly at the end of that range. The predicate admits
that placement when the dispatch instruction is PUSH_EXC_INFO, the previous
instruction is the raw interruptible backward latch or leaves the frame, and
no ordinary jump targets the dispatch block. Generators stay outside.

### `py_k76_loop_exit` (3.10-3.14)

The exit of an infinite loop is taken from the unconditional jumps that leave
its range. A jump to an instruction in front of the loop header is accepted
when it reaches the header of the enclosing loop being recovered (the exit was
threaded into the outer latch), or when a handler dispatch block lies between the target and
the header (the loop is in an out-of-line block and returns to ordinary
code). Otherwise the loop is not recovered. This closes the last row of the
table above for protected and unprotected code alike.

## Guards added after the review (hole closure)

All are refusals; none admits anything.

- **Ordinary jump into a handler block** (3.11-3.14, in `py_k76_block_order`):
  a jump from outside `[dispatch, after)` of a plain try to an instruction
  inside it is refused. Handler blocks are entered through the table only.
- **Handler exit kind** (3.13, 3.14, same walk): a handler suite that falls
  through must leave with the uninterruptible clause-end jump; an
  interruptible `JUMP_BACKWARD` there is a source `continue` or `break`. 3.12
  uses the interruptible jump for both and is not judged.
- **Else suite ending with a leaving branch** (3.13, in the marker proof):
  when every handler leaves and the else suite ends with an `if` without
  else whose body leaves, the join keeps the try-end marker; without it and
  with a statement following, the else spelling is refused. 3.12 does not
  keep that marker.
- **No known line in front of a pass** (3.11-3.14, marker proof): a pass
  behind a try is refused when no line of the statement in front of it is
  known. A rule that refused every pass behind a compound-ended suite was
  tried and withdrawn: genuine source has such passes (project fixtures
  `merged_protocols`, `branches`, K72) and they compare equal.
- **`py_k76_loop_exit`**: a backward exit is accepted only when the loop
  header lies inside a handler block and the target lies between that try's
  protected end and its dispatch block. The enclosing-loop-header exemption
  in `recover_range` additionally needs the inner loop to end at or behind
  the outer latch, or the instruction behind it to be the outer latch.
- **`py_k76_forever_exit`** (3.10-3.14, `recover_range`): an exit behind the
  range being recovered must be the enclosing loop's exit; no handler of a
  try inside the loop may leave to the instruction behind the latch while
  the loop's exit is elsewhere.
- `py_k76_block_order` now walks `match`/`case` suites like any other suite.
- I11b narrowed three of these rules and tightened two (see `PYTHON_I11b.md`).

## Not opened: the plain decision reducers

The reducers of K42, K48, K53 and the shared branch proofs stay closed for
every code object that owns exception entries. Opening seventeen of their
gates recovered 13, 9, 24 and 19 more standard-library objects on 3.10-3.13
without a strict mismatch on any compiler-made input. The single-fact edit
sweep refused that step: in the newly recovered functions it found retargeted
jumps, changed constant operands and one widened exception entry that still
produced structured source which did not compare equal. Those reducers check
their decision graph, not every target of the surrounding code, and nothing
in the exception table proof replaces that. The measurements, the seeds and
the per-gate attribution are in `private_docs/evidence/python/K76`.

## Bounds

Every walk has depth below 65 and charges the shared 8,388,608-unit work
budget per node. Line positions are loaded only when a candidate pass exists
(at most 1,048,576 positions, charged). The adjacency scan charges one unit
per instruction and runs only after the cheap position tests. No field was
added to `py_code` and no local to `recover_range`.

## Line tables

Two proofs read the input's line table. A genuine compiler output always
satisfies them. An input whose line table was removed is refused wherever the
proofs need a line. An input whose line table was edited can still present a
try-end marker as a source pass in shapes other than the 3.12 loop-ended
suite; that limitation existed before K76 and is narrower now.

## Tests

`tests/python/k76.cmake` registers `test_k76.py` for 3.10-3.14. It checks the
five fixtures against per-release snapshots with the unchanged comparator,
the named recoveries and refusals of each release, nine hand-built inputs
that differ from a recovered control in one fact, and every single-fact edit
(`k76/edits.py`) of the selected functions: an edited copy is either refused
or compares equal.

## Hooks in existing files

| File | Edit |
|---|---|
| `xxdecompiler_python_compose.c` | `py_compose_try_bounds`: dispatch at the loop range end |
| `xxdecompiler_python_regions.c` | `recover_range`: one call at the infinite-loop exit; `py_recover`: loop markers behind `py_k72_markers`, block order and pass markers behind `py_table_tree_proof` |
| `xxdecompiler_python_table_proof.c/.h` | two read-only record accessors appended |

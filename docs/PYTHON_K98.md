# K98: 3.14 table order within the work budget, chained decisions, borrow model facts

K98 works on 3.14 objects of real compiled files that stayed fallbacks. New code is in
`src/xxdecompiler_python_k98.c` / `.h`; every hook returns at once on other releases, except the detached-print reason
(below), which applies to every release. Each change either makes an existing proof cheaper, admits a shape an
existing proof already checks, or corrects a fact of the 3.14 borrow model. The strict comparator
(`tests/python/compare_code.py`) still decides every accepted object.

## Constant/name table order within the work budget

The 3.14 table-order policy of `py_recover` (first-use order, unused constant slots, unused name slots) compared every
constant load with every pool slot, and `py314_pool_find` scanned the pool for every lookup. Modules with large
constant tables (`html/entities.py`, `locale.py`, `stringprep.py`) ran out of the 8,388,608-unit work budget.
`py_k98_pool314` and `py_k98_pool_find` keep the same decisions and reasons through a value index of the pool:

- a slot is "used" by a load when the loaded constant, or one of its nested tuple/frozenset/slice parts, is that
  slot's object or has the same value (`py314_same_value`); identity up to depth 65, value equality up to depth 64,
  as before;
- candidates are looked up by a value hash that equal values always share (ints by value, str/bytes by kind, length
  and bytes, tuples/frozensets by kind and length, every other object by identity) and are confirmed by
  `py314_same_value`; `py_k98_pool_find` returns the lowest equal slot, as the scan did;
- the index is cached per code object in `py314_state` and charged to the shared work budget (sort, per slot,
  per nested part, per candidate).

When the index does not apply (another release) the old scans run unchanged.

Finishing large inputs within the budget exposed two edited-bytecode shapes (K76 edits of `k79/edits79.py`) that the
policy accepted although the printed source compiles to a different pool order. Constant tuples and frozensets are
folded by the 3.14 optimizer and appended in fold order (the flow graph's block order). K98 now refuses ("folded
constant order retains optimizer history") a code object in which a folded slot is first used earlier, both in the
layout and in the source lines, than a lower folded slot. Every slot a load reaches (the constant and its nested parts,
which are folded first) counts as used there; loads that the code generator adds as it emits them (a call's keyword
names, an import's from-list, a class pattern's attribute names, a class body's `__static_attributes__`) are not folds
and their slots are excluded. In the 3.14 stdlib this refuses only `typing.py <module>`, which was refused before.

## Chained comparisons and negated decisions before a copied exit

3.14 has no `RETURN_CONST`: a constant return is `LOAD_CONST` + `RETURN_VALUE`, and a small `return None` exit is
copied into its predecessors. Two checks treated that pair as a 3.12/3.13 late-folded constant:

- `py_plain_chain` (`if 0 <= i < n:` followed by the implicit return) now limits the `RETURN_CONST` clone check to
  3.12-3.13;
- `py_k53_chain_terminal` and `py_k53_last_not` (`if not a or not b or not c: raise`) admit 3.14 with the same line
  marker requirement as 3.13, and the late-folded `RETURN_CONST` refusal applies to 3.12-3.13 only.

On 3.14 the compiler copies a small exit block into every jump that reaches it, so the last test of a chain never
targets the continuation after the cleanup pop when that continuation is such a block (`py_k98_copied_exit`); the
chain proof refuses that layout (found as a K76 edit of `k95/nested_chains.py near_return`).

On 3.14 the negated-last-term decision is not used when the suite holds an assert (`LOAD_ASSERTION_ERROR` between the
test and its target, `py_k98_last_not_assert`): such a K76 edit of `k54/fixtures/flow_positive.py assertion` verified
through the earlier recovery and would otherwise become an unprintable fallback.

## Borrow model facts (3.14)

- **Copied exit blocks.** 3.14 copies an exit block of at most four instructions into a predecessor; the copy keeps
  the original's source lines. A copy that no printed statement owns now takes its line group from the printed
  original (the identical exit block that a jump reaches; all such originals must agree), instead of inheriting the
  group of the preceding store, which predicted a `STORE_FAST_LOAD_FAST` that line numbers prevent
  (`py_k98_exit_copy_groups`).
- **Inlined comprehension restores.** The restore of a local saved by `LOAD_FAST_AND_CLEAR` is emitted as
  `STORE_FAST_MAYBE_NULL`, which becomes `STORE_FAST` only after the superinstruction pass: it never fuses with the
  next load or store (`py_k98_restore_store`). The restore is recognised as a plain `STORE_FAST` after `SWAP 2` of a
  local loaded by `LOAD_FAST_AND_CLEAR` before it, following the comprehension's loop exit, its cleanup's `POP_TOP`
  or another restore.
- **Try statements.** Measured on 3.14.5 compiled source: the continuation of a try statement stays unborrowed
  (as after a try whose handlers all exit, which the model already cut) when its last handler is bare, or when one
  handler ends in `return`/`raise` while another falls through; with only typed, falling-through handlers, or with a
  finally suite, it is borrowed. `py_k98_try_cut` adds those try statements to the model's cut sites for plain
  try/except statements (no else, no finally, not except*), with the cut fixed at the end of the protected suite: with
  a falling-through handler the else/outside spellings differ in meaning, so no choice is offered.

## Detached definitions whose body does not print

A recovered function inside a fallback class whose body cannot be printed (`py_print_body` fails in
`detached_definition`) had no reason, so `py_creation_declined` did not retry creation preparation for its
generator-expression children, and they were lost. It now gets the same reason a failed root print sets
("source constant/expression/signature is not faithfully representable").

## Tests

`tests/python/test_k98.py` (`k98.cmake`, ctest `xxdecompiler_python_k98_3XX`) compiles the sources under
`tests/python/k98/` with each available 3.10-3.14 interpreter (compile only), runs the driver and the strict
comparator, and checks snapshots under `k98/expected/py3XX`. On 3.14 the VERIFY functions must verify and the REFUSE
near misses (one fact each) must stay refused:

| near miss | differs from | fact | reason kept |
| --- | --- | --- | --- |
| `pool_fold <module>` | `pool <module>` | one more statement with a folded shift | table order |
| `chains cell` | `chains item` | a second chained comparison joined by `and` | value/stack merge |
| `chains scan` | `chains item` | the chained comparison is a `while` test | value/stack merge |
| `borrow_exits finish_else` | `borrow_exits close` | an else suite | borrowed-load flags |
| `borrow_exits close_finally` | `borrow_exits close` | a finally suite | finally copy effects |

# K95: real compiled 3.10-3.14 bytecode (exit layouts, chained comparisons, implicit copies, slices)

K95 works on objects of real compiled 3.10-3.14 files that stayed fallbacks in I16. It adds no admission: every change
selects another equivalent spelling of an already recovered tree, or lets an existing recovery accept one more exact
bytecode shape. The unchanged proofs (table order `py_scope_order`, K42 `py_clone_spelling`, the K68 pool ledger,
F1/K85/K86/K87 reviews) run on the result, and the strict comparator checks every fixture. New code:
`src/xxdecompiler_python_k95.c`, `src/xxdecompiler_python_k95.h`.

## Exit layout proof for the K91 spellings (`py_k95_order`)

K91 respells `if t: A; return X` + `B; return X` as `if t: A` / `else: B` + `return X` on 3.14. On 3.10-3.13 the
copies depend on the statement shape: an unconditional jump to an exit block of at most four instructions is replaced
by a copy (MAX_COPY_SIZE), a conditional jump keeps its target, and an exit without a line of its own (the implicit
`return None`) is copied per jump predecessor. The K91 merges (own copy in k95.c, if/elif chains of the function body
only) are kept only when every removed return R satisfies:

- R is a straight block of at most four instructions (counted by offset: a 3.12+ `RETURN_CONST` is two normalized
  ops) ending in the return, with no other jump, stop, setup, block or yield;
- nothing jumps into R and no exception entry starts, ends or lands there; the instruction before R falls through
  into it and is not a `NOP` (the line marker left by an unconditional jump with a line of its own that the compiler
  replaced by a copy of an explicit return);
- R repeats the exit F the arm now reaches instruction by instruction (for the implicit return: R is `return None`).

Then `py_scope_order` decides. Refusal fixtures (accepted mismatches of the first K95 builds): `k95/exit_layout.py`
`binding` (3.12/3.13: a conditional jump reaches the `LOAD_CONST` half of a `RETURN_CONST`) and `lookup_legacy`
(3.13: `NOP` before the copied return).

## Chained comparisons before an implicit return (`py_k95_chain_falloff`, `py_k95_chain_implicit`)

`print_tidy.c` kept every terminal `return None` explicit in a body with an `if` testing a chained comparison or with
an `assert`. An explicit `return None` has a line of its own, so the compiler shares it instead of copying it; I16
accepted wrong spellings (`if 1 <= x <= 3: f()` printed with `return None` compiles with a jump over the chain cleanup
on 3.12, and with another false-edge target on 3.10/3.13). Now both spell the implicit fall-off on 3.10-3.13, and
`py_plain_chain` consumes the final `LOAD_CONST None; RETURN_VALUE` as the implicit return only when the true suite
ends in its own exit (3.10, 3.12, 3.13; 3.11 keeps its proven rule). Fixture: `k95/chains.py`.

## Implicit exit copies without redirected jumps (`py_k95_copies`, 3.10/3.11)

K42 proves the implicit-return spelling from exit copies only when it redirected a jump. Nested ifs that fall off the
function end kept explicit `return None` (None allocated before later constants). Last table-order retry: when every
`LOAD_CONST None; RETURN_VALUE` of the code object is an implicit copy by the K42 line rule (its instructions and every
edge into it carry one line), the code object is recorded in `py_source.k95_copies` and nested terminal returns may
print as the fall-off; `py_scope_order` must accept, else the record is removed. 3.10 keeps the K42 single-return rule
(an `else: return None` arm would print `else: pass`). Fixture: `k95/copies.py`.

## Slices in a cloned while test (plain.c `expression_op`)

`while n and line[n - 1:n] in s:` compiles the test twice (rotated loop). `BUILD_SLICE` and `BINARY_SLICE` are now
expression operations of the cloned decision region; the clone is still compared instruction by instruction.
Fixture: `k95/slices.py`.

## Chained comparison as the last operand of a value and/or (`py_k95_chain_stub`)

`return a or 0 <= c <= 5`: the compiler replaced the jump from the chain's success path to the join by a copy of the
join's exit block, which follows the chain cleanup `SWAP 2; POP_TOP`. When the recovered range ends exactly at that
cleanup and the copy repeats the block (at most four instructions, loads/stores/`RETURN_VALUE` only, nothing jumps
into it), the chain is the range's value and the block is recovered once at the join. Fixture:
`k95/chain_values.py` (`near_call` stays a fallback: its join continues with a call).

## Chained-comparison if at the end of an enclosing suite (`py_k95_chain_end`)

`if d: if 0 <= c <= 5: f()` (and `if d and 0 <= c <= 5:`, which compiles the same): the chain's false edge leaves to
the end of the enclosing arm. `py_plain_chain` refused a failure target equal to the range end; on 3.10-3.13 it now
takes it (the end must be inside the code), and the copy of the continuation after the cleanup is still compared
instruction by instruction with the block at the failure, which may then lie after the range. Fixture:
`k95/nested_chains.py` (`near_disjunction`, a chain after `or`, and `near_return` stay fallbacks).

## Folds left in a match pattern (`scopes.c` `expr`)

`py_tables_bridge` rewrites a retained pattern constant in place into a `PE_CONDITIONAL` fold before K86's check
refuses it ("retained scalar constant has no spelling inside a match pattern"). When the order proof was run a second
time (K95's copy and merge proofs call `py_scope_order` again), the walk found a conditional, not a constant, and
accepted the pattern, printing `case [2 if 17 else 17, token]`, which does not compile. `expr` now refuses any
conditional under `o->pattern` with the same reason; a conditional is never a valid pattern. Found by the K76 const
edits of `protocols/src/match_or_join.py` (`terminal`, 3.10/3.11); no source fixture can reach it (only an edited
constant index does), so the full sweep is its test.

## 3.14 coverage

The chain-end and copied-exit helpers include 3.14 (`py_k95_chain_end`, `py_k95_chain_stub`). A copied exit claimed
at the end of a 3.14 chain records its source-continuation owner mapping in `py314_state.chain_copies`; the final
owner pass copies the continuation identities onto the claimed copy before the 3.14 line-group and borrowed-load
proofs run, so `stored = enabled or 0 <= c <= 5; return stored` keeps its store on the assignment line and its load on
the return line. The 3.12-3.14 loop-chain adapter and the 3.14 while-condition slice scanners cover the corresponding
`in_loop` and `slices` fixtures. All ordinary functions in `chain_values.py` and `nested_chains.py` verify on 3.14;
`near_call`, `near_disjunction` and `near_return` remain intentional fallback controls.

## Tests

`tests/python/test_k95.py` (`xxdecompiler_python_k95_310` .. `_314`): every fixture under `tests/python/k95` compiled
by the running interpreter, strict comparator, required verified functions per release, snapshots under
`k95/expected/py3XX`.

# K91: real compiled 3.14 bytecode (exit spellings, late constants, suspension None, borrow layout)

K91 works on objects of real compiled files that stayed fallbacks. It adds no admission: every change either selects
another equivalent spelling of an already admitted tree, or corrects a fact of an existing model. The unchanged proofs
(table order `py_scope_order`, the K68 pool ledger, the 3.14 borrow model, F1/K85/K86/K87 reviews, the exception-table
proof) run on the result. New code: `src/xxdecompiler_python_k91.c`, `src/xxdecompiler_python_k91_folds.c`,
`src/xxdecompiler_python_k91.h`. All of it is 3.14 only.

## Exit spellings (`py_k91_tails`, `py_k91_order`)

The compiler copies an exit block of at most four instructions into every jump that reaches it. Region recovery then
sees `if t: A; return X` followed by `B; return X`. That spelling is equivalent, but it generates X and the names and
constants of B in another order than the statement the compiler saw. After the table-order proof refused the recovered
spelling (and the existing `py314_return_tails` retry failed), these rewrites are tried; the table-order proof must
accept one:

- `if t: A; return X` + `B; return X` -> `if t: A` / `else: B` + `return X` (omitted when X is the value the suite
  falls to, for example the implicit None);
- `if t: A; return None` + a tail that raises or returns elsewhere -> `if t: A` / `else: tail`;
- applied recursively inside the new suites (elif chains);
- `if t: T = a` / `else: T = b` made by such a merge -> `T = a if t else b` (second variant);
- `while True:` -> `while 1:` when the pool keeps the generated 1 as slot zero.

Every rewrite is a syntactic equivalence; a failed attempt restores the tree from an undo log (96 statements).
When a merge removes a `return None`, the printed suite ends in an exit without a line of its own, which the compiler
copies into every jump that reaches it: every `LOAD_CONST None; RETURN_VALUE` exit of the code must then have exactly
one predecessor (jump or fall-through), else the merges are refused (`shared_none_exit`). The final full-fixture sweep
found two K76 jump edits of `k91/exit_spellings.py` (`ensure`, `throttle`) that retarget a jump to another copy of the
exit; without this check they were printed as equivalent source that compiles to separate copies.
A `break` spelling for a cloned `return None` inside the last loop was tried and removed: the table model accepted a
spelling whose instructions differ (`_pyrepl/historical_reader.py search_next`).

## Late folded constants (`py_k91_fold_tables`)

3.14 folds constant operations in the flow graph: operands are generated as constants, the result is appended to the
pool, unused operands are removed (slot zero is always kept). A printed literal would be generated in place. K68
recovers a suffix derived from one retained seed; K91 respells every other constant of the late suffix as one folded
operation: `1 << n`, `a << n`, `(v - 1) + 1`, `seed << n` / `seed * b` / `seed + b` (integers), `p / q` on small
integers or `(2 * v) / 2` (floats), `'c' * n` or `'left' + 'right'` (ASCII strings, bytes). Operands equal to a pool
value use that pool constant, so the table proof checks their generation order; new string, bytes and float operands
are `PE_K91_LITERAL` nodes, which the proof accepts only after another constant was generated (an unretained operand
cannot be slot zero). Folded tuples, sets and negations in the suffix stay with the existing literal model. The retry
runs the same input checks as K68 (`py_k59_original`, `py_input_proof`, `py_k59_constants`) and only in the final
order retry (`py_source.k91_folds`): exploratory order proofs of other passes never respell constants (when they did,
four verified objects were lost to a wrong alternative).

## Suspension None

- `scopes.c`: `await` and `yield from` generate the None they send (3.14, non-legacy traversal).
- `py_k91_suspension_none`: the hidden `LOAD_CONST None` before a 3.14 `SEND` is a use of its pool slot
  (`pool_index.c`, and the unused-constant check in `regions.c`).

## Borrow model facts (`borrow314.c`)

- `py_k91_small_exit`: after a try statement whose handlers all exit, a continuation of at most four instructions
  (counted before folding and before `LOAD_GLOBAL` absorbs `PUSH_NULL`) that returns or raises, outside every protected
  range and directly after the protected suite, is copied into the suite's block: no cut, the borrow pass visits it.
  Calibrated with 24 compiled tails (`work/K91/exp/c2.py`).
- `py_k91_closure_groups`: the local loads of a closure tuple take the line group of the function expression.
- `py_k91_borrow_check`: one retry after a borrow refusal:
  - `if t: return a` + `return local` -> `return a if t else local` when the else load is a strong `LOAD_FAST` between
    two `RETURN_VALUE` instructions; the join is recorded as `py_plain_value_tail` records it
    (`py314_value_join_record`);
  - an inlined comprehension whose `STORE_FAST target` and next local read are separate instructions gets a line break
    before the following clause, or before the first clause when the element is read next; the walker gives a clause
    on its own line a line group and the target store that group (`py314_state.k91_breaks`).
  The table-order proof and the borrow model run again; on failure everything is restored.

## Generator loops (`loops314.c`)

`py314_plain_while` refused every generator. `py_k91_generator_wrapper` / `py_k91_generator_loop` admit the reducer
when the generator normalizer claimed the whole exception table, or the only entries are the wrapper (to the final
`CALL_INTRINSIC_1 3` / `RERAISE 1`, with lasti, depth zero) and suspension cleanup, and the loop lies inside them.

## Not done

- 3.10-3.13: unchanged. The exit spellings verified 9-17 objects per release there but accepted three wrong spellings
  (the order proof of those releases does not check constants in every body).
- Negative folded operands (`-1/2`), set display element order, generator expressions with multi-line clauses,
  one-line `for x in y: stmt`, loops in coroutines with an `await` in the body.

## Tests

`tests/python/test_k91.py` (`k91.cmake`, tests `xxdecompiler_python_k91_310..314`): four original MIT fixtures under
`tests/python/k91`, compiled by the running interpreter, strict comparator, snapshots under `k91/expected/py3XX`.
On 3.14 every code object must verify and 18 functions are checked for the selected spelling, including controls that
must keep the other spelling (two explicit returns, `while True`, plain literals, a one-line comprehension, a try
followed by a long continuation).

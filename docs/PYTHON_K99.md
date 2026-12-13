# K99: 3.6-3.9 value tails, negated and-tests and threaded chained comparisons

All new code is in `src/xxdecompiler_python_k99.c` / `.h`; existing files carry one-line hooks marked `/* K99 */`.
Every rule is gated to 3.6-3.9 (3.7-3.9 where noted) and to code objects without exception entries.
Fixtures: `tests/python/k99/sources` (original MIT sources), harness `tests/python/test_k99.py`, `k99.cmake`,
snapshots and pins `k99/expected/py36..py39`.

## Rules

1. **Copied terminal value tails** (`py_k99_values_supported`, `py_k99_values_chain`; hook in `values.c`
   `py_values_tail`). A returned Boolean or conditional value (`return a or (b if c else d)`,
   `return a or b < c < d`) whose join jump the peephole pass replaced by a copy of the `RETURN_VALUE` it named.
   `py_values_tail` (3.10-3.14 until now) proves the copies identical, contracts them back into forward join edges
   in a private graph view and recovers the value there. K99 admits 3.6-3.9 code objects without exception entries
   that are not generators, and lets the walk step over the 3.6-3.9 chained-comparison stack spellings only:
   `DUP_TOP ROT_THREE` directly before a `COMPARE_OP`, and the `ROT_TWO POP_TOP` cleanup (normalized as `COPY 1` /
   `SWAP 2`; the raw opcodes are checked). The value recovery of the contracted graph states them.
   On 3.6-3.9 no jump may name a copied `RETURN_VALUE` other than the last one: the peephole pass threads a
   `JUMP_IF_*_OR_POP` straight to the copy, and contracting that copy would accept a retargeted outer jump
   (`k95/chain_values.py` edits). Such a code object is refused (one line in `py_values_tail`, `/* K99 */`).
   Likewise a `JUMP_IF_*_OR_POP` that names another conditional jump is refused (`py_k99_unthreaded`): the
   3.6-3.9 peephole pass always threads it (same sense to the target, other sense past it as `POP_JUMP_IF_*`).
   **Work budget.** On 3.6-3.9 `py_values_tail` first runs `py_k99_values_prescan`, a necessary condition of its
   walk (two terminal leaves reached before any backward or outside jump), charged one unit per instruction, before
   the `VALUE_CAP` charge. Without it, large modules (the 150-function K66 batches of `k79/edits79.py`) ran into the
   module-wide proof work limit and lost edits that I18 verified.
2. **`if not a and b:` with an else suite on 3.7-3.9** (`py_k99_negated_and`, `py_k99_identity`; hook in
   `k48.c` `py_k48_negated_and`). 3.7 stopped spelling `not a` in a jump context as `UNARY_NOT`: the first term jumps
   on the true value to the else suite. K48's proof (3.10+) applies unchanged; K99 opens it for a raw
   `POP_JUMP_IF_TRUE` on 3.7-3.9 and adds the 3.7/3.8 identity/membership spelling (raw `COMPARE_OP` 6..9) to K48's
   refusal of identity terms, whose negation the AST optimizer folds into the complementary operator.
   `py_k99_negated_body` keeps an empty body (last test jumps to the very next instruction) with the nested-if
   proofs that I18 already used; admitting it lost 24-27 K66 jump edits per release.
3. **Chained comparisons threaded through the arm exit** (`py_k99_chain_thread`, `py_k99_chain_cleanup`; hooks in
   `legacy_tests.c` `py_legacy_chain_test` and `legacy_control.c` `py_legacy_control_chain`). A chained comparison
   test at the end of an enclosing arm (`if a: if 0 <= b < 5: ...` with an else/elif) names the outer join, because
   the peephole pass threaded its exit through the arm's own exit jump. Accepted only when the instruction at the
   region end is a plain forward `JUMP_FORWARD`/`JUMP_ABSOLUTE` that names exactly that join; the effective target
   is the region end. For a positive chain the cleanup jump behind `POP_TOP` is then a forward `JUMP_ABSOLUTE` to the
   same join (normalized as `JUMP_FORWARD`; the raw opcode and a forward raw operand are checked).
4. **Negated chain followed by `continue`** (`py_k99_chain_skip`; hook in `py_legacy_control_chain`). The jump behind
   the last test of `if not a < b < c: continue` names the loop header directly instead of the `continue` jump behind
   the cleanup. Accepted only when both are plain unconditional jumps that name the same instruction (3.7-3.9).

## Refusals kept (pinned in `test_k99.py`)

- `retry_loop` (`while`: `if not a and b: ... else: continue`): backward conditional edge.
- `draw` (`while 1`: negated chain with `continue`, then a return): backward jump/continue target.
- `compound` (`if not (A and B and C is None)`, last term an identity test): conditional value/stack merge
  (only the whole-group `not (...)` spelling is faithful; no proof states it yet).
- `either` (`if a or 8 <= b < 10`, a chain as the last term of an `or`): conditional value/stack merge.
- 3.6: `grouped` (`if not a and (b or c)`, 3.6 `UNARY_NOT` form) stays refused as before.

# K53: CPython 3.10-3.13 unprotected code, round 3, and table order on 3.10-3.14

All K53 logic is in `src/xxdecompiler_python_k53.c` (private interface `src/xxdecompiler_python_k53.h`).
Shared files carry one-line hooks. Every rule either proves a bytecode fact completely or is an exact
source equivalence. It never transforms instructions and never bypasses the shared admission
(`py_damaged_code`, `py_proof_code`, `py_input_proof`). When a rule does not apply, the established
path and its named fallback stay.

## Control-flow proofs (unprotected 3.10-3.13)

| Proof | Shape | Checks |
|---|---|---|
| `py_k53_body_join` (in `py_plain_while`) | `while a and b:` whose body ends in an if/else (or a last `if`) that joins at the first instruction of the cloned latch test | Only a forward jump from inside the body `[body, tail)` whose target is exactly `tail` is accepted. A continue always jumps back to the loop header, never to `tail`. Jumps into the middle of the latch stay refused. The clone proof of the latch run is unchanged. |
| `py_k53_loop_exit_entry` (in the conditional-value guard of `recover_range`) | `if not m: continue` (or a break, or an if/else in which every path continues or breaks) followed by `v = A if c else B` | The earlier if has no else, and every path of its body ends in continue/break. Nothing outside `[first, join)` jumps into `(first, join]`, so the value has one entry. No exception table, cleanups or generator machinery. |
| `py_k53_last_not` (in the branches decision reducer) | `if not a or not b or not c:`, `if a and b and not c:` (3+ tests whose last test is a forward `POP_JUMP_IF_TRUE` out of the suite) | The last test's exits are swapped and its value is spelled `not c`. Identity, membership and None leaves are excluded by K48's `k48_negations`, because their negation is another opcode. The rest of the reducer's proof (one outside exit, no alternate entry) is unchanged. |
| `py_k53_chain_terminal` (after `py_plain_chain` in `py_k42_chain`) | `if a <= b < c: S` followed by `T`, where S ends in return or raise | Each test but the last jumps to the cleanup `POP_TOP`. S directly follows the last test, is acyclic and keeps its edges inside itself, and the instruction before the cleanup is a frame exit. The last test jumps to `T` itself, or to an identical copy of `T`'s small frame-leaving start: at most 8 instructions, identical ids, args, flags and raw opcodes, placed after another frame exit, with no other entry. Single entry is checked for the tests, the cleanup, S and the copy. On 3.13 the decision's line-marker NOP must precede S, because a suite that shares the decision's line cannot be printed. A module or class body is accepted only when S ends in raise. |
| `py_k53_tail_op` (in `py_plain_value_tail`) | `f(a, x if c else y)` as the last statement of a scope; the compiler copies `CALL; POP_TOP; return None` into both arms | The copied suffix may also contain `POP_TOP`, `LOAD_CONST None`, `RETURN_VALUE`, matched from the end. The caller still requires identical instructions (id, arg, flags, raw opcode) in both copies and a single entry. |

## Table order (3.10-3.14)

CPython allocates co_consts/co_names/co_varnames entries in code-generation order. The traversal in
`scopes.c` replays that order on the recovered tree.

* **With exit None** (`py_k53_with_none_mode`). The normal exit of a `with` calls `__exit__(None, None, None)`,
  and an `async with` awaits `__aenter__` with a None send value. Both allocate None where they are emitted:
  after the body, or after the context expression. This was modelled for 3.14 only; it now also covers
  3.10-3.13. On 3.10-3.13 a return/break/continue inside the with keeps the established traversal, which
  has no None claim at the unwind. A probe showed that modelling the unwind would admit a recovered
  `return <copied exit>` spelling of a `break` that does not compile to the same bytecode.
* **Named handler cleanup None** (`py_k53_handler_model`, `py_k53_handler_unwinds`). A handler
  `except E as name:` ends with `name = None; del name`. Its None is allocated after the body, or earlier
  where a return/break/continue inside the body unwinds the handler. A literal return value
  (`py_k53_folded_return` on 3.10-3.13, the existing 3.14 rule otherwise) loads after the cleanup; any
  other value loads before it. Two exclusions apply:
  * Returns of None are not modelled, because CPython copies the implicit None exit per predecessor.
  * The whole model is off for a code object in which a try else suite or a handler body ends in
    `return None`. Those suites can spell copied exits. `mailbox._lock_file` showed that a correct None
    model would otherwise admit such a spelling, which mismatches.
* **try/except/else** (`py_k53_try_else`, retry in `py_history_order` after K48's retry). From 3.11 on,
  CPython emits a try's else suite before its handlers. The retry applies only when every handler body
  leaves on every path (return, raise, continue, break). In that case `try: B / except: H` followed by X is
  the same program as `try: B / except: H / else: X`. For each such try without else, finally or except*,
  a prefix of the following statements (longest first) becomes the else suite, and the first arrangement
  that passes `py_scope_order` is kept. Only statements without their own exception-table layout move:
  no try, with, finally, match, async for, await, yield or comprehension, and never `return None`. Their
  handlers would be laid out differently in the two spellings; `contextlib._GeneratorContextManager.__exit__`
  showed the difference. Bounds: a quarter of the remaining work (at most 262,144 units), 32 try
  statements, 64 attempts. Every change is undone when no arrangement passes.

## Tests

`tests/python/test_k53.py` (`xxdecompiler_python_k53_310..313`) compiles the six fixtures in `k53/src` and
compares them with their snapshots in `k53/expected/py31x`. `try_else` is a named refusal on 3.11, where
the protected-region proof is outside K53. The test then applies hand-built counterexamples:

* a body join into the middle of the latch;
* a second entry into a value arm;
* an identity leaf as the negated last term;
* a different copied continuation;
* a true suite that jumps into the continuation;
* a different copied return;
* the with None and the handler None each swapped with a later constant (table permutations);
* swapped names in the try-else function (this one verifies strictly with the continuation spelling);
* a handler that falls through into the code after the try (3.12+).

Each must be refused or verify strictly.

# Python 2.7 phase 4: protected blocks

The release-local adapter recovers `SETUP_EXCEPT`, `SETUP_FINALLY` and
`SETUP_WITH` in `src/xxdecompiler_python_py27_exc.inc`. It shares the bounded
frame stack and exact logical-jump replay in `xxdecompiler_python_py27_flow.inc`.
The 3.x exception and cleanup passes are unchanged.

Typed handlers require a duplicated exception type, an expression, exact
`COMPARE_OP 10`, a popping false jump to the next handler, the type/value/
traceback discards, and a proven binding. Bare handlers discard exactly three
values. Normal try exits, retained handler exits, removed return exit jumps,
`else` joins and `END_FINALLY` must all agree. Handler alias bindings retain
Python 2 semantics; there is no Python 3 alias deletion or `POP_EXCEPT`.

Unoptimized `exec` functions preserve explicit read-only global lookups.
Implicit `AssertionError` producers belonging to a proven `assert` do not
create or deduplicate a declaration; ordinary explicit global reads still do.

Finally regions retain one suite and prove their `POP_BLOCK; LOAD_CONST None`
normal entry and matching `END_FINALLY`. Managers additionally prove
`WITH_CLEANUP; END_FINALLY` and their entry binding. Nested managers are printed
as nested `with` statements, which reproduce multiple-item bytecode.

The stack model follows the compiler's conservative stack-size history:
three slots for typed handler state and finally suites, and four reserved
slots in a manager body. This is a compilation model, not a claim about the
interpreter's live stack on every path. The exact existing stack-size,
constant/name-pool, line-table and permutation proofs still run. Protected
functions also prove fast-local first-use order, including alias and tuple
bindings. A binding never bypasses the ordinary function/name scope refusal.

Protected loop lookup traverses proven statement frames. `CONTINUE_LOOP`
requires a matching enclosing loop and an active protected block. A plain
`JUMP_ABSOLUTE` cannot replace that unwind. A continue in a finally suite is
refused because Python 2.7 does not allow that syntax. Breaks and returns use
the existing statement representation with the enclosing protected frames.
All setup jumps and protected continues participate in the peephole replay.

The shared damaged-input and whole-code admission remains before recovery of
every code object. New frame, handler, binding, scan, allocation and output work
uses existing caps and budgets. No interpreter is used by the library.

`tests/python/test_py27_protected.py` has original compile-only controls and
hand-mutated bytecode refusals. `tests/python/py27_protected` holds separate
MIT sources, deterministic pyc data, manifests and new native snapshots.
Snapshots are generated with `make_py27_fixtures.py --root ... --console ...
--work ... --update-snapshots` and checked by CTest. The unchanged strict
comparator decides verification; emitted programs are never executed.

Unproven expression frames, nested/attribute/subscript bindings, generator or
closure protocols, large operands and ambiguous peephole histories retain
named fallbacks. Extending those requires a proof of their evaluation order,
compiler table allocation and protected block behavior. See reports/K36.md
for measured remaining clusters and preservation audits.

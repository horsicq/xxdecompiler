# Provenance of unreachable compiler epilogues, Python 3.6-3.9 (K63)

Source: `src/xxdecompiler_python_legacy_provenance.c`. Tests: `tests/python/test_k63_provenance.py`,
fixtures `tests/python/k63`.

## What the compilers emit

The 3.6-3.9 code generators emit every suite in source order and close it with the epilogue of the
statement that owns the suite. They do so whether or not the suite can reach its end. The table was
derived by compiling small sources with the four interpreters and reading the instructions
(`work/K63/model` in the K63 lane holds the probes); nothing was run.

| Suite | 3.6 | 3.7 | 3.8 | 3.9 |
|---|---|---|---|---|
| `if` body that has an `else` | `JUMP_FORWARD end` | same | same | same |
| loop body | `JUMP_ABSOLUTE header`, `POP_BLOCK` | same | `JUMP_ABSOLUTE header` | same |
| `try` body of `try/except` | `POP_BLOCK`, `JUMP_FORWARD else` | same | same | same |
| handler body | `POP_EXCEPT`, `JUMP_FORWARD end` | same | same | same |
| handler body with `as name` | `POP_BLOCK`, `POP_EXCEPT`, `LOAD_CONST None` | `POP_BLOCK`, `LOAD_CONST None` | `POP_BLOCK`, `BEGIN_FINALLY` | `POP_BLOCK`, `POP_EXCEPT`, `LOAD_CONST None`, `STORE name`, `DELETE name`, `JUMP_FORWARD end` |
| after the last handler | `END_FINALLY` | same | same | `RERAISE` |
| `with` body | `POP_BLOCK`, `LOAD_CONST None` | same | `POP_BLOCK`, `BEGIN_FINALLY` | `POP_BLOCK`, `LOAD_CONST None`, `DUP_TOP`, `DUP_TOP`, `CALL_FUNCTION 3`, `POP_TOP`, `JUMP_FORWARD exit` |
| `try` body of `try/finally` | `POP_BLOCK`, `LOAD_CONST None` | same | `POP_BLOCK`, `BEGIN_FINALLY` | `POP_BLOCK`, a copy of the `finally` suite, `JUMP_FORWARD exit` |
| `finally` suite | `END_FINALLY` | same | same | `RERAISE` (behind the exceptional copy) |
| code object | `LOAD_CONST None`, `RETURN_VALUE` | same | same | same |

The reachable continuation of a bound handler name, of `with` and of `finally` (the cleanup entry
that the block setup targets) follows these instructions and is part of the same walk.

The peephole pass then changes the stream in two ways, and in no other way that touches these
instructions:

- Everything between a `RETURN_VALUE` and the next jump target of the unoptimized code is removed.
  A label that only an unreachable or removed jump names still stops the removal. The 3.8 pass also
  stops at an `END_FINALLY` and the 3.9 pass at a `RERAISE`, and leaves that instruction in place.
  The code generator itself omits the final `LOAD_CONST None; RETURN_VALUE` when the last block
  already returns.
- A jump whose target is an unconditional jump is retargeted to that jump's own (not yet threaded)
  target, and a `JUMP_FORWARD` becomes `JUMP_ABSOLUTE` when that happens. The pass keeps the width
  of the instruction: when the absolute address does not fit, the jump stays as it was. A jump to
  `RETURN_VALUE` would become a `RETURN_VALUE`; this never happens at a statement label.
- The 3.9 copy of a `finally` suite on the normal path is source, not an epilogue. It is removed
  together with its jump when the `try` body ends with a return; only that form is modelled.

The pass is skipped when the line table holds an address step of 255. Such a code object keeps its
fallback: the model describes the output of the pass.

## The proof

1. `py_legacy_provenance_dead` (original graph, before recovery). An unreachable block is admitted
   as a candidate only when every instruction is in the epilogue vocabulary (`POP_BLOCK`,
   `POP_EXCEPT`, the two unconditional jumps, `LOAD_CONST`, `RETURN_VALUE`, `END_FINALLY`,
   `RERAISE`, `BEGIN_FINALLY`, `POP_TOP`, `DUP_TOP`, `CALL_FUNCTION`, name stores and deletes).
   Anything else is source the compiler could not reach and keeps the old refusal. Candidates are
   recorded per instruction in the arena-owned legacy facts of the code object.
2. Recovery runs through the unchanged shared admission (`py_damaged_code`, `py_proof_code`,
   `py_input_proof`). No instruction is rewritten.
3. `py_legacy_provenance_finish` (recovered statement tree, called from `py_legacy_finish`). It
   proves every instruction that carries the inaccessible mark, the candidates of step 1 and the
   instructions the older proofs (K44, K50, K56) marked alike. One class is left to its own proof:
   a code object without candidates of step 1 whose inaccessible jumps the K40 suite-placement
   proof owns (`PY_LEGACY_MULTI`), because that proof places them after its own tree repairs.
   - The statement in front of an unreachable run is found through instruction ownership.
   - From that statement the walk goes outward: suite, owning statement, its suite, and so on. At
     every level it predicts the epilogue from the table and compares each instruction, reachable or
     not: raw opcode, operand (the single `None` constant; the bound name against the handler
     header and against the reachable copy; the `with` call arity), jump spelling and jump target.
     An unreachable epilogue instruction must not start a source line.
   - A jump target is the position the same walk computes for the label (end of the `if`, end of
     the handler part of the `try`, behind the unmatched reraise, loop header), or, for a threaded
     jump, the label of the jump found there. An unthreaded jump to an unconditional jump is
     accepted only when the final address of the threaded target cannot fit the instruction.
   - Recovery writes `continue` or `break` for a suite exit that the peephole pass threaded to the
     loop. Such a statement is the epilogue jump itself: when the epilogue does not follow it, the
     walk reads the epilogue in front of it (`POP_EXCEPT` or `POP_BLOCK` and the jump).
   - A handler without statements owns no instruction; its position is the end of the suite in
     front of it plus its header (`DUP_TOP`, the type, the match, three pops, the binding setup).
   - The walk stops at the first reachable position behind the run that is a label. A following
     statement in the same suite is never acceptable there: it would be unreachable source.
   - Every marked instruction must be claimed exactly once.
4. Three placements are decided by the instructions alone and are repaired in the tree, because the
   recovered statements are otherwise identical and the body in question cannot fall through:
   - an unreachable jump behind an `if` without `else` moves the statements up to the jump target
     into the `else` suite;
   - an unreachable handler exit that passes the end of a `try` whose handlers all leave moves the
     statements up to its target into the `try` `else` suite;
   - an epilogue that survives behind a `return` proves a jump target in between: the following
     statements are the `else` suite of the nearest preceding `if` whose body ends with a return,
     or of the nearest preceding `try` whose handlers all leave.
   After a repair the whole proof starts again on the new tree.

Refusals name the first unexplained instruction with the reason
`unreachable compiler block requires scope/exit provenance`.

## Guards

- A jump prefix (`EXTENDED_ARG`) larger than the final argument needs records jumps the peephole
  pass deleted in front of the target, for example an `if/elif` chain of returns. Flat recovered
  suites would not reproduce it, so a code object with candidates of step 1 and such a prefix is
  refused.
- A protected closure below a body that already fell back is not admitted as a detached child by
  the legacy creation proof. Recovering it would withdraw the placement of its own children, so it
  keeps this fallback.
- Unreachable user code (statements behind a terminal statement, the 3.9 copy of a `finally` suite)
  is outside the vocabulary or fails the walk. `async with`, `async for`, `except*` and `match` end
  the walk with a refusal. The statements of a `finally` suite that belongs to a `try` with handlers
  own no instruction in the recovered tree, so a walk that would have to pass through that suite is
  refused; a walk that ends in front of it is not.
- A code object that has no inaccessible instruction at all is outside this proof. A hand-built
  object from which a predicted epilogue was removed entirely is judged by the older proofs.

## Bounds

Statement nesting 64, 64 repairs per code object, 262,144 statements, and the shared work budget:
every scan, lookup step and walk step is charged to `py_source.work`. The index of statements and
expression identities is arena-owned and built once per repair. No field was added to `py_code`;
the candidate map is one pointer in `py_legacy_cleanup_facts`. `recover_range` is unchanged.

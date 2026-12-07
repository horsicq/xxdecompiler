# Protected continuations without source loops

K80 adds three bounded recovery contracts for CPython 3.12 and 3.13, with
3.14 using the same dispatch where its original admission permits it. The
3.10 and 3.11 paths retain their existing reducers.

* A NOP immediately before the next try's protected body can be that try's
  prologue. The preceding try must have one terminal bare handler, the next
  handler island must follow it at the same stack depth, and the NOP must
  have the exact raw spelling and ordered source lines. The normal graph
  must be acyclic. No ordinary jump may enter either side of the prologue.
  Exception preparation and composition use the same predicate.
* A value return immediately after a protected call belongs to that call's
  return expression when it is not followed by an ambiguous NOP marker. A
  duplicated conditional call continuation can then be
  factored after proving both operands preserve every pending stack value,
  both call/return suffixes have identical opcodes, operands and flags,
  all evaluations have the same exception transfer, and no outside edge or
  handler enters the reduced region. The conditional retains its own source
  identity. Its two physical return sites retain the return's identity.
  The 3.14 path also requires its Boolean producer and registers the copied
  value join with the existing borrowed-load proof.
* A conditional return outside all active try and cleanup regions can use
  the ordinary value-tail reducer even when another part of the function
  has exception entries. The entire consumed span must have no covering
  exception entry, handler target, protocol skip, setup or generator operation.
  It must also lie outside a natural loop. This includes an ordinary tail
  following a completed PEP 709 comprehension. The ordinary reducer still
  checks the complete copied suffix and every incoming jump.

These are local proofs. They do not open all branch reducers in protected
code. Every path retains damaged-input admission, the shared raw instruction
proof, K61's complete exception-table proof and the existing K76/I11b checks.
No input instruction is rewritten by K80, and no public API changes.

New candidates are capped at 32,768 operations and 1,024 exception entries.
They must be optimized function scopes, excluding class and type scopes.
The line reader caps positions at 1,048,576, uses the arena and charges the
whole-input work budget. Recursive operand recovery keeps the existing
64-level limit. No field or code-sized local was added to `py_code` or
`recover_range`.

`test_k80.py` compiles the original MIT sources in `k80/sources`, checks five
new snapshots with the unchanged comparator, runs isolated one-fact refusal
witnesses, and exhausts K76's jump, constant, line and table edits over the
newly recovered controls. The inputs and output are never executed. Header
edits are isolated because a malformed sibling can otherwise refuse a whole
unit and mask another witness.

The remaining nested branch, try-end marker, manager cleanup and conditional
comprehension-filter layouts retain their original refusals. An attempted
try-end-marker admission was removed because it supplied no recovery gain;
K76's marker checks remain intact. General finally copy recovery is unchanged.

## Round 2

Five further local contracts, all in `src/xxdecompiler_python_k80.c`:

* `py_k80_else_tail` (3.11-3.14): a try whose else suite ends with a nested
  try. The nested try defers its shared terminal suffix (the normal exit that
  the inner handlers also end with) because the outer try is active; the outer
  try now factors that deferred suffix exactly like a deferred body suffix. The
  suffix must be a straight terminal block (at most 64 instructions, ending in
  RETURN_VALUE, no jump, setup or generator protocol), lie inside the else
  range, and nothing but the try itself may reach its continuation (no jump
  targets it and the instruction before it does not fall through). Handler
  suffix comparison and every later proof are unchanged.
* `py_k80_branch_deferred` (3.11-3.14): an if statement whose arm ends with
  such a deferred suffix. When the if ends its range the suffix is forwarded
  to the enclosing consumer; otherwise the if's own continuation must be an
  identical terminal copy (opcode, operand, flags, raw spelling and exception
  coverage per position) and the arm's suffix becomes a cloned exit of it.
* `py_k80_with_return_arm` (3.10-3.13): `return` without a value inside a
  with suite. The manager recovery claims the return line's NOP marker, the
  normal exit call copy and the None return; the if arm was left empty. The
  return pair is restored as the arm's return statement only when the arm is
  exactly marker + one recorded normal-exit copy of the active manager + a
  None return in the release's raw spelling.
* `py_k80_crossed_exit` (3.11 only, try/except only, no cleanups; the entry
  test admits 3.10 but `terminal_tail` requires 3.11 or later, so the 3.10
  path is unreachable, I12 review note): every
  false edge of a decision whose suite ends the frame gets its own copy of the
  implicit return, so the later test's copy lies behind the arm end. The later
  copy (at most 4 straight instructions, ending in RETURN_VALUE, one entry,
  identical to the copy at the arm end, outside every exception entry and
  handler) is a cloned exit of the first; the test is treated as jumping to
  the arm end. A wider variant that admitted finally copies produced accepted
  mismatches on the fixtures and was withdrawn.
* `py_k80_legacy_exit_entries` (3.10, refusal): a with exit copy entered by
  both a POP_JUMP test and an unconditional jump is no compiler layout (the
  compiler gives that test its own copy). This closes the inherited accepted
  mismatch round 1 found (`manager_branch`, jump edit 4 -> 24). FOR_ITER
  exhaustion and break edges keep their established sharing.

`test_k80r2.py` compiles `k80/sources/round2.py` (original MIT), checks the
five release snapshots and the structured set per release, requires
isolated refusals of every exception-entry depth/lasti edit and of the
proof-specific copy edits, refuses the 3.10 shared-exit witness, and runs the
exhaustive K76 edit sweep over all five functions. Seven accepted mismatches
of that sweep are inherited from I11b (same edit, same output with the I11b
driver) and pinned in `KNOWN_INHERITED`: a with suite's final normal return of
a non-None constant without the return line marker (3.10, 3.12, 3.13, 3.14)
and three 3.14 docstring-constant edits of copied implicit returns.

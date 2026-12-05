# Legacy typed-handler else ownership

`xxdecompiler_python_legacy_else64.c` proves the success-only suite of a
Python 3.6-3.9 try/except whose compiler places the else after its handlers.
It extends region bounds without rewriting instructions, changing graphs,
creating code views, or admitting code objects independently.

The caller has passed the shared damaged-input and original-code proofs and
parsed the original block-stack protocol. The new proof requires:

- An exact raw `JUMP_FORWARD` immediately before dispatch enters the byte
  immediately after the final unmatched reraiser. The reraiser is
  `END_FINALLY` on 3.6-3.8 and `RERAISE 0` on 3.9.
- At most 63 typed, unbound clauses. Every nonterminal clause has one
  `POP_EXCEPT` restoring this dispatch, followed by its final raw
  `JUMP_FORWARD`. All those jumps skip a nonempty else to the same continuation.
- A terminal value return restores this dispatch implicitly on 3.6/3.7, or
  with exact `ROT_FOUR; POP_EXCEPT; RETURN_VALUE` on 3.8/3.9. At least one
  other clause must supply the common continuation. Literal returns on
  3.8/3.9 require exact `POP_EXCEPT; LOAD_CONST; RETURN_VALUE` instead.
- A nested protected entry intersecting else has its entire protected range
  and dispatch within else. An overlapping outer protected range is refused.
- The normal try exit is the sole foreign jump into else. Every jump or setup
  from else stays within it or reaches its exclusive continuation.
- Forward absolute jumps within else are refused. Arm joins require the
  compiler's relative spelling; threaded absolute joins need their own proof.

Header matching, setup identity and original offsets, depth and saved-block
identity, raw stacksize, flags, local address spaces, table order, constants,
line-dependent compiler history, child publication and final instruction
accounting remain owned by the existing admission and recovery pipeline.
No line marker is erased or synthesized. Nested else statements use the same
range recovery and admission as all other source statements.

Release, region, reraiser and handler checks precede whole-input scans.
Every header, exception entry and instruction inspected spends the existing
whole-input work budget. No state was added to `py_code` or `recover_range`.
An unsuccessful proof returns zero and grants no permission or persistent state.

`tests/python/test_k64_protected.py` compiles original MIT fixtures, changes
code objects only as data, and recompiles recovered source. It checks every
structured claim with the unchanged comparator, including its
`--unit-report` CLI for controls. One-fact mutations preserve line metadata;
the 63/64-clause boundary and an eight-unit work budget test explicit bounds.
Neither fixtures nor recovered programs are executed or imported.

Bound aliases, bare clauses, pending finally exits, suspending cleanup,
protected continue/break unwinds and overlapping outer coverage remain with
their existing proofs or explicit fallback reasons. This change has no public
API, ABI, console option or raw-backend effect.

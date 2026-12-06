# K70: legacy asynchronous manager and compiler allocation proofs

This change affects CPython 3.6 through 3.9. Public API, ABI, raw output,
`py_code`, recursive recovery frames and work limits are unchanged.

## Shared asynchronous exit suites

For 3.6 through 3.8, the admission requires the original sequence
`BEFORE_ASYNC_WITH; GET_AWAITABLE; LOAD_CONST None; YIELD_FROM;
SETUP_ASYNC_WITH`. Both await triples must already have the suspension
proof's classification. The setup must target exactly
`WITH_CLEANUP_START; GET_AWAITABLE; LOAD_CONST None; YIELD_FROM;
WITH_CLEANUP_FINISH; END_FINALLY`.

A normal body ends with its paired `POP_BLOCK` and a None marker in 3.6/3.7,
or `BEGIN_FINALLY` in 3.8. A 3.6/3.7 terminal return can instead
unwind through this shared suite. The 3.8 cloned pending-exit form remains
refused. Ordinary jumps cannot enter acquisition/cleanup interiors or leave
the body across an unproven boundary. The original setup still owns the
block stack; the acquisition operation owns the source `async with` header.

Only after these facts hold are the hidden interpreter state and exit slot
contracted. The existing raw stack-size replay retains an independent view;
its 3.7/3.8 async setup has normal effect zero and exceptional effect +5.
The 3.6 compiler replay remains unchanged. The old generator publication
refusal is lifted only when every cleanup is an asynchronous manager and
every exception region is already claimed. General protected suspension
retains its refusal. The ordinary 3.9 cleanup recognizer can consume the
previously blocked setup through its existing full suppression/exit proof. A 3.9
None/RETURN pair directly before the exceptional dispatch is retained as a
return inside the manager suite; alternate entries after its exit call are
refused. Normal completion instead jumps over the exceptional dispatch.

Every path still goes through damaged-input admission, shared code and test
proofs, source ownership, compiler tables, and final K61/K66 admission.
Neither raw instructions nor operands are rewritten. The setup and hidden
role maps remain owned by the existing arena-backed legacy cleanup model.

## Python 3.8 allocation order

The 3.8 compiler visits a shared final suite before its protected body when
allocating names, locals and constants. Scope traversal now follows this
compiler order for both `PS_FINALLY` and a composed `PS_TRY` final body.
Other releases retain their established traversal.

A constant allocated earlier in that final suite may consequently load
later on the wire. The history hook admits this only when the earlier slot
is actually loaded inside an already proven shared final suite and the
current load lies inside its protected body. The final source traversal
still checks all tables independently, including first use, unused slots
and parameter/local order.

A threaded backward conditional depends on the peephole pass. All newly admitted asynchronous manager scopes request the existing physical
line proof. Shared 3.8 final suites containing a backward conditional request
that proof as well. A recovered large expression that introduces a 255
line-table address delta would disable jump threading for the whole scope;
that output remains a named fallback. The existing line proof and comparator
are unchanged.

## Bounds and tests

At most 64 shared async manager regions are admitted by the new planner.
All scans charge the existing whole-input work budget. Non-generator scopes
are rejected cheaply by the existing unclaimed-cleanup policy. The arena,
normal graph, source depth, expression and output caps continue to apply;
in particular a 64-manager source can reach the earlier normal-graph work
limit. Eight sequential managers are a positive control; 64 and 65 are
explicit bounded refusals at their respective checks.

`tests/python/test_k70.py` uses original MIT compile-only fixtures, new
snapshots for the four matching compilers, and hand-built one-fact edits.
It checks every structured object using the unchanged strict comparator.
Cases cover acquisition/suspension/cleanup opcodes, send values, setup
kinds and targets, alternate entries, flags, stack sizes, unused table
slots, remapped allocation order, pending returns and physical line limits.
The full K66 edit campaign and an additional campaign over the new fixtures
are separate final-driver checks. No fixture, upstream input, standard
library input or recovered source is executed or imported.

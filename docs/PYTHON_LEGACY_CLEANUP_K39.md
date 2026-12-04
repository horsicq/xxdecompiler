# Python 3.6-3.9 protected cleanup proofs (K39)

The structured backend retains the raw release, operands and instruction origins. It adds two bounded protocol families, without changing the public API, raw output, comparator or pinned coverage baselines.

## Shared cleanup suites

Python 3.6 and 3.7 use one finally suite for normal completion, exceptions and pending returns. Synchronous with statements use WITH_CLEANUP_START, WITH_CLEANUP_FINISH and END_FINALLY. Python 3.8 normal completion uses BEGIN_FINALLY; its CALL_FINALLY and POP_FINALLY pending exits remain refused.

The private cleanup planner validates the complete entry, marker, cleanup and ending sequence. Ordinary edges must respect both source suites. Every accepted with suppression sequence has all three operations. Handler binding cleanup must clear and delete exactly the bound name. Python 3.6 restores its handler triple before normal binding cleanup; 3.7 and 3.8 restore it afterward. The block-state solver checks that each binding cleanup starts with the exact active handler triple.

Only after that proof does the analysis project hidden why, saved-exception and manager-exit state out of the expression stack. Exceptional edges retain their unwind depth and source owner. The source try/finally, with, or exception binding represents dispatch and pending exits. User expressions cannot consume the projected protocol slots. The raw compiler graph separately proves co_stacksize; runtime expression depths are not used to invent compiler metadata.

Terminal returns in shared 3.6/3.7 cleanup suites are supported when the exact terminal boundary is present. Cleanup transfers, suspension, foreign entries, cross-suite branches, unowned 3.8 selector operations and unproved nesting remain named fallbacks. There is a 64-region cap, the existing arena/graph/stack limits, and bounded work.

## Handler returns and compiler epilogues

Before 3.8 a handler RETURN_VALUE can unwind its three saved exception slots directly. Admission requires both the validated active block/depth and complete typed saved triples. Ordinary pending values do not qualify.

An implicit None tail is discarded only after a live validated handler reraiser, with a matching exception dispatch. A finally-copy reraiser does not provide that proof. Exact dead POP_EXCEPT plus forward jump epilogues following a straight handler raise, and unmatched bare-handler END_FINALLY epilogues, have separate provenance checks. Other dead operations remain fallbacks.

Compiler-generated call/map key tuples are distinguished from folded tuple displays. The 3.6 folded scalar-tuple proof checks the bounded unfolded compiler peak, pool admission and forward control graph. It admits at most 64 scalar elements, at most 120 normalized operations and 255 constant slots, with no extended instructions or loops. The existing unfolded-width proof must also be available. Duplicate keyword names, absent pool scalars and changed stack sizes are refused.

A protected statement proof refuses constant expressions whose emitted spelling has an unproved compiler-elision history. Raw NOP and constant/pop mutations are also excluded from newly admitted protocols. Shared damaged-input and whole-code admission remain mandatory for children, detached bodies, probes and retries.

The final statement guard runs after assertion rewriting. Negating identity or membership comparisons must not invert the raw comparison operand. New pre-3.8 protected assignment expressions are refused when they could change the unit's assignment spelling and invalidate an independently recovered sibling.

Private protocol facts live in a bounded arena allocation after the immutable normalized origin map. The recursive py_norm frame retains its original size. The normalizer unit test checks that layout, and the existing depth-64 modern value and exception-tail tests remain required.

## Verification

Configure XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS with matching 3.6, 3.7, 3.8 and 3.9 interpreters. CTest registers xxdecompiler_python_legacy_cleanup_k39_36 through _39. All fixtures and outputs are compiled and compared, never executed. The test script's --write-expected mode regenerates this family's snapshots only after strict comparison. Existing snapshot gains use tests/python/regenerate_snapshots.py.

Counterexamples cover markers, suppression, stack sizes, saved slots, pool members, keyword names, foreign entries, escape edges, missing cleanup endings, dead epilogue kinds, erased statements and resource caps. Remaining CALL_FINALLY/POP_FINALLY exits, cleanup overrides outside the terminal template, general protected loop exits and other compiler histories must retain fallbacks until separately proved.

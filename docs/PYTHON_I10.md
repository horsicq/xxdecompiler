# I10 admission after wave-nine integration

K69-K73 recovery remains behind the existing input, scope, exception-table,
block-stack and R1-R7 checks. R6 follows K66. No public API, recursive code
state, input-work cap or allocation limit changes.

The legacy R6 edit bank also runs on 3.10. Its name-spelling, lexical-scope,
fast/cell/global binding, constant-test and comprehension table facts apply
to that compiler too. The comprehension proof requires the matching
`<listcomp>`, `<setcomp>` or `<dictcomp>` name, the implicit `.0` parameter,
ordinary function flags, used constant slots and a nonconstant filter test.
Fast local reads need a parameter, a binding in the body or a recovered dead
binding. Every scan charges the existing work budget and keeps the existing
table caps.

A two-value 3.10 assignment must retain the compiler's `ROT_TWO`, as on
3.6-3.9. Small acyclic, unprotected 3.10 branches also retain the physical
exit block when an inner test skips a terminal raise and the outer else
suite. Statement ownership distinguishes these nested statements from the
branches inside one compound condition. The proof excludes loops, generators, protected input and bodies of
256 bytes or more.

For 3.6-3.7, a restored `POP_EXCEPT; JUMP` handler exit keeps its unmatched
`END_FINALLY`. Terminal returns have a different compiler history and are
excluded from this additional check. The new legacy conditional-to-exit
check likewise applies only to bodies below 256 bytes. Extended arguments
and larger source-line spans have different optimizer histories and remain
under the established proofs.

`test_i10_r6.py` retains the six original R6 residual witnesses, the deleted
handler marker and terminal-return controls. `test_i10_names.py` checks the
3.10 function/module/class spelling boundary. `test_i10_310.py` replays all
291 accepted mismatches found by the extended 3.10 bank, with matching
compiler controls and strict comparison. The normal R6 generator retains
all edit kinds on 3.10 through `r6/edits310.py`; unedited relocation preserves
code bytes and line starts.

The final integration report records full gates, per-object preservation,
edit-bank results, frame size and any remaining gaps. These finite checks
are not a universal proof of source correctness.

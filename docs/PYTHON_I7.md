# I7: K50-K55 integration

The integration combines the six lanes built on I6. Public interfaces, raw output,
the strict comparator and coverage baselines are unchanged.

The legacy protected epilogue adapter (K50), ordinary branch/lambda adapter (K51)
and compiler-history adapter (K55) retain their separate admission contracts.
History checks remain keyed by the original instruction view and constant pool.
The epilogue ownership hook follows the existing dead-block proof, before history
and unreachable-instruction accounting.

The modern protected-suite extension (K52) composes with ordinary proofs and
table-order recovery (K53). An exception-free private span is available only after
the existing span proof admits its range, incoming edges and protection ownership.
Original-code admission and final exception coverage remain mandatory. K52's
withdrawn 3.12 finally-marker experiment is not included.

K54 owns the 3.14 annotation signature, borrowed-load, line-plan and detached-call
state. K53's table-order models and K52's protected-suite hooks also remain active
on that release. The combined decision reducer keeps K53's final negated operand
and K54's positive two-operand admission, with a single dispatch and the source
context required by the shared negation helper.

No field is added to `py_code`, and no code view or scalar local is added to
`recover_range`. The MSVC recursive frame remains 0x2C58 (11,352 bytes), below the
0x2F38 limit.

Verification is compile-only: all lane counterexamples, complete-module and
per-object set inclusion against I6 and each lane, modern upstream identities,
the damaged-file gate, snapshot regeneration and both frontends on Python 3.13
`os.pyc`. The regeneration tool includes I6 and K50-K55 in its preservation
references. Unsupported shapes retain their existing named refusals.

Commands, exact coverage and remaining limits are recorded in `reports/I7.md`
and the I7 evidence directory under `qt5/private_docs/evidence/python`.

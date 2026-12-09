# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""R8 compile-only refusal tests (review lane, refusals only).

Every edit listed here, and every unedited function marked 'refused', was
accepted with source that does not recompile to the input before R8 (an
accepted mismatch). They must now be refused (fallback or failed); the
controls ('verified') must stay strictly verified. Edit tuples are the
instruction-index edits of K66's blockedit.py (3.6-3.9) or K76's edits.py
(3.10-3.14). Nothing is imported or executed.

Facts behind the refusals (src/xxdecompiler_python_r8.h):
- 3.6-3.9: a threading witness that names the final address and lies behind
  the jump's target would need a loop header jumping backward elsewhere, and
  conditional jumps are emitted forward only (I11 `checked_tail`);
- 3.7-3.9: a jump width chosen for an `else` jump the peephole pass deleted
  behind a return is not reproduced by recovered suites (width history);
- 3.11: a handler never leaves backward into the protected or else suite of
  its own try (K76 pinned `pages_else`);
- 3.14: the latch of an infinite loop names its `while True:` line
  marker (K76 pinned 3.14 set, except `loop_in_handler` exc_end 2 +1).
"""
import argparse, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
MINOR = sys.version_info[1]
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / ('k66' if MINOR <= 9 else 'k76')))
if MINOR <= 9:
    import blockedit as E
else:
    import test_proof_gaps as H
    import edits as E

LOOPS = HERE / 'k75' / 'sources' / 'loop_exits.py'
WIDTH = HERE / 'r8' / 'sources' / 'width_history.py'
LAYOUT = HERE / 'k76' / 'fixtures' / 'handler_layout.py'
HOLES = HERE / 'k76' / 'fixtures' / 'hole_closure.py'
EXITS = HERE / 'k76' / 'fixtures' / 'loop_exits.py'
REVIEW = HERE / 'i11b' / 'sources' / 'review.py'
# The boundary moves by one statement between 3.6/3.7 and 3.8/3.9: the
# mismatching paddings are refused, their neighbours stay verified.
WIDTH_36 = [(WIDTH, 'plain_30', [], 'verified'), (WIDTH, 'plain_43', [], 'refused'), (WIDTH, 'plain_44', [], 'refused'),
            (WIDTH, 'plain_45', [], 'refused'), (WIDTH, 'plain_46', [], 'verified')]
WIDTH_38 = [(WIDTH, 'plain_30', [], 'verified'), (WIDTH, 'plain_43', [], 'verified'), (WIDTH, 'plain_44', [], 'refused'),
            (WIDTH, 'plain_45', [], 'refused'), (WIDTH, 'plain_46', [], 'refused')]
# F1 finish: 3.6 judges width history too (negated jump tests modelled, folded code
# left unjudged); plain_45 was accepted with a mismatch there and is now refused.
WIDTH_36_ONLY = WIDTH_36
# (seed, function, edits, unedited expectation)
CASES = {
    6: [(LOOPS, 'checked_tail', [('jump', 8, 13)], 'verified')] + WIDTH_36_ONLY,
    7: [(LOOPS, 'checked_tail', [('jump', 8, 13)], 'verified')] + WIDTH_36,
    8: [(LOOPS, 'checked_tail', [('jump', 7, 12)], 'verified')] + WIDTH_38,
    11: [(LAYOUT, 'pages_else', [('jump', 46, 27), ('jump', 46, 32)], 'verified'),
         (REVIEW, 'for_handler_if', [('jump', 27, 12)], 'verified')],
    14: [(HOLES, 'loop_after_try', [('jump', 22, 11)], 'verified'),
         (HOLES, 'loop_in_handler', [('jump', 39, 19)], 'verified'),
         (HOLES, 'nested_forever', [('jump', 20, 9), ('jump', 25, 2)], 'verified'),
         (EXITS, 'scan', [('jump', 57, 6)], 'verified'),
         (EXITS, 'poll', [('jump', 28, 4)], 'verified')],
}
CASES[9] = CASES[8]


def batch(driver, work, stem, name, text, muts):
    if MINOR <= 9:
        return E.run_batch(driver, work, stem, name, text, muts)
    return E.run_batch(driver, work, stem, name, text, muts, False)


def compiled(text):
    return E.module(text, '<seed>') if MINOR <= 9 else H.module(text)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    a = p.parse_args()
    if MINOR not in CASES:
        print('R8: no cases for 3.%d' % MINOR)
        return 0
    work = a.work / ('py3%d' % MINOR)
    work.mkdir(parents=True, exist_ok=True)
    failures, checked = [], 0
    for seed, name, edits, unedited in CASES[MINOR]:
        text = dict(E.functions(seed))[name]
        base = [c for c in E.tree(compiled(text)) if c.co_name == name][0]
        known = set(E.mutations(base))
        for m in edits:
            if m not in known:
                failures.append((name, m, 'edit is not generated for this release'))
        muts = [('none',)] + list(edits)
        rows, module_status = batch(a.driver.resolve(), work, 'r8_%s_%s' % (seed.stem, name), name, text, muts)
        if module_status == 'does_not_compile':
            failures.append((name, 'module', module_status))
        got = {r['i']: r for r in rows}
        for i, m in enumerate(muts):
            checked += 1
            r = got.get(i)
            want = unedited if m == ('none',) else 'refused'
            if r is None:
                failures.append((name, m, 'edit not applied'))
            elif want == 'verified' and r['status'] != 'verified':
                failures.append((name, m, 'control', r['status'], r['reason']))
            elif want == 'refused' and r['status'] not in ('fallback', 'failed'):
                failures.append((name, m, r['status'], r['reason']))
    for f in failures:
        print('FAIL', f)
    print('R8 3.%d: %d cases, %d failures' % (MINOR, checked, len(failures)))
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

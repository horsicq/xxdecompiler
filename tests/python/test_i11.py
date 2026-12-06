# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I11 compile-only single-fact edits for 3.6-3.9 loops (K75 fixtures and a plain
tested while). Each edit was accepted with source that does not recompile to the
input before I11 (an accepted mismatch); every edit must now be refused, and the
unedited controls must stay strictly verified. Nothing is imported or executed.

Facts behind the refusals:
- the 3.6-3.9 peephole pass threads every jump, reachable or not, that names an
  unconditional jump whose final address fits its width (a jump to itself is
  its own threading);
- 3.6-3.9 never keep an unused True constant for a constant loop;
- a 3.6/3.7 while header directly follows its SETUP_LOOP.
"""
import argparse, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'k66'))
import blockedit

MINOR = sys.version_info[1]
LOOPS = HERE / 'k75' / 'sources' / 'loop_exits.py'
PLAIN = HERE / 'i11' / 'sources' / 'plainwhile.py'
# (seed, function, edits); edit tuples are blockedit's (instruction indices).
CASES = {
    6: [(LOOPS, 'skip_or_stop', [('const', 9, 0), ('const', 9, 1), ('jump', 5, 3)]),
        (LOOPS, 'checked', [('jump', 18, 21)]),
        (LOOPS, 'wait_forever', []),
        (PLAIN, 'keep', [('const', 9, 0)]),
        (PLAIN, 'flagged', [])],
    8: [(LOOPS, 'one_pass', [('jump', 6, 5)]),
        (LOOPS, 'one_pass_numeric', [('jump', 6, 5)]),
        (LOOPS, 'checked', [('jump', 17, 20)]),
        (LOOPS, 'wait_forever', []),
        (PLAIN, 'keep', []),
        (PLAIN, 'flagged', [('jump', 1, 6)])],
}
CASES[7] = CASES[6]
CASES[9] = CASES[8]


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    a = p.parse_args()
    if MINOR not in CASES:
        print('I11: no cases for 3.%d' % MINOR)
        return 0
    work = a.work / ('py3%d' % MINOR)
    work.mkdir(parents=True, exist_ok=True)
    failures, checked = [], 0
    for seed, name, edits in CASES[MINOR]:
        text = dict(blockedit.functions(seed))[name]
        base = [c for c in blockedit.tree(blockedit.module(text, '<seed>')) if c.co_name == name][0]
        known = set(blockedit.mutations(base))
        muts = [('none',)] + list(edits)
        for m in edits:
            if m not in known:
                failures.append((name, m, 'edit is not generated for this release'))
        rows, module_status = blockedit.run_batch(a.driver.resolve(), work, 'i11_%s_%s' % (seed.stem, name), name, text, muts)
        if module_status != 'compiled':
            failures.append((name, 'module', module_status))
        got = {r['i']: r for r in rows}
        for i, m in enumerate(muts):
            checked += 1
            r = got.get(i)
            if r is None:
                failures.append((name, m, 'edit not applied'))
            elif m == ('none',):
                if r['status'] != 'verified':
                    failures.append((name, 'control', r['status'], r['reason']))
            elif r['status'] not in ('fallback', 'failed'):
                failures.append((name, m, r['status'], r['reason']))
    for f in failures:
        print('FAIL', f)
    print('I11 3.%d: %d cases, %d failures' % (MINOR, checked, len(failures)))
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

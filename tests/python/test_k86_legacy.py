# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K86 3.6-3.9: one-fact constant edits that F1 accepted with a mismatch (compile only).

Every row is a real compiled function of the running interpreter edited in exactly one constant slot
(K66's block-stack generator, tests/python/k66/blockedit.py). Each must end refused with the stated
reason: the peephole pass of 3.6-3.9 leaves pool and branch facts no source spelling recreates.
The fixtures are compiled, decompiled and compared, never imported or executed.
"""
import argparse, ctypes, json, sys
if sys.platform == 'win32':  # a driver crash ends with its code, never a Windows dialog
    ctypes.windll.kernel32.SetErrorMode(ctypes.windll.kernel32.SetErrorMode(0) | 0x0001 | 0x0002 | 0x8000)
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'k66'))
import blockedit as B
MINOR = sys.version_info[1]
TRUE_TEST = "3.7-3.9 delete a true constant's POP_JUMP_IF_FALSE test"
NO_OWNER = 'only call keyword names, map keys or an import list name a constant no instruction loads'
BEFORE = "a folded container's element constant precedes the container in the pool"
ORDER = 'constant first-use order retains optimizer history'
# (seed, function, edit, minors, expected reason)
ROWS = [
    ('i13/sources/review.py', 'folded_string', ('const', 4, 1), (7, 8, 9), TRUE_TEST),
    ('fixtures/src/branches/if_else.py', 'choose', ('const', 10, 3), (6,),
     '3.6 folds a negative number into a fresh constant slot per use'),
    ('remnants/src/literal_slots.py', 'choose', ('const', 15, 0), (6,),
     '3.6 adds a keyword-name, key or fromlist tuple after every constant used before it'),
    ('k23/compare_decompilers_portable_worker.py', 'main', ('const', 147, 0), (6,), NO_OWNER),
    ('py27/src/expressions.py', 'expressions', ('const', 11, 3), (7, 8), ORDER),
    ('fixtures/src/p3/call_variants.py', 'f', ('const', 50, 6), (9,), NO_OWNER),
    ('remnants/src/literal_slots.py', 'choose', ('const', 23, 5), (7,), BEFORE),
    ('remnants/src/literal_slots.py', 'choose', ('const', 23, 1), (8, 9), NO_OWNER),
    ('py27/src/expressions.py', 'expressions', ('const', 12, 3), (7, 8), ORDER),
    ('py27/src/expressions.py', 'expressions', ('const', 13, 3), (9,), ORDER),
]


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    failures, count = [], 0
    for rel, name, m, minors, reason in ROWS:
        if MINOR not in minors: continue
        count += 1
        text = dict(B.functions(HERE / rel))[name]
        label = '%s.%s %r' % (Path(rel).stem, name, list(m))
        rows, _ = B.run_batch(a.driver, a.work, 'k86l_%s_%s_%d' % (Path(rel).stem, name, count), name, text, [m], timeout=300)
        got = (rows[0]['status'], rows[0].get('reason')) if rows else ('not applied', None)
        if got != ('fallback', reason): failures.append((label, 'required fallback (%s), got %r' % (reason, got)))
    print(json.dumps(dict(release='py3%d' % MINOR, rows=count, failures=len(failures))))
    for f in failures: print('FAIL', f)
    return 1 if failures or not count else 0


if __name__ == '__main__':
    raise SystemExit(main())

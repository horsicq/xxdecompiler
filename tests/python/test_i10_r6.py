# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Permanent compile-only replay of R6's six remaining legacy witnesses."""
import argparse
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'r6'))
import edits as E
import blockedit as B

p = argparse.ArgumentParser()
p.add_argument('--driver', required=True, type=Path)
p.add_argument('--work', required=True, type=Path)
a = p.parse_args()
a.work.mkdir(parents=True, exist_ok=True)
specs = [(HERE/'r6/src/wave8.py', 'two_tests_raise', [('k66','jump',3,12)])]
specs += [(HERE/'r6/src/wave8.py', 'bare_return', [])]
seed = HERE/'k63/sources/bare_tail.py'
text = dict(B.functions(seed))['f']
code = next(c for c in B.tree(B.module(text, '<seed>')) if c.co_name == 'f')
end = next(i for i,row in enumerate(B.decode(code)) if row['name'] in ('END_FINALLY','RERAISE'))
specs += [(seed, 'f', [('del',end)])]
if E.MINOR == 8:
    specs += [(HERE/'k63/sources/finally_handler_raise.py', 'f', [('arg',32,4),('arg',33,4)])]
results = []
for seed, name, mutations in specs:
    text = dict(B.functions(seed))[name]
    rows, status = E.run_batch(a.driver.resolve(), a.work, name, name, text, [('none',)] + mutations)
    assert status == 'compiled', (name, status)
    assert rows[0]['status'] == 'verified', (name, rows[0])
    assert len(rows) == len(mutations) + 1, (name, rows)
    assert all(r['status'] == 'fallback' and r['reason'] for r in rows[1:]), (name, rows)
    results.extend(dict(r, seed=seed.stem, function=name) for r in rows)
(a.work/'summary.json').write_text(json.dumps(results, indent=2)+'\n')
print(E.TAG, 'controls', len(specs), 'refusals', sum(len(s[2]) for s in specs))

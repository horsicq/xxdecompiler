# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K66 one-fact refusal tests for block-stack protected code, Python 3.6-3.10 (compile only).

Every case in k66/cases.json is a real compiled function of the running
interpreter edited in exactly one fact (a jump target, a constant slot, a
block instruction erased, moved by one instruction or respelled) for which the
I8 driver printed structured source that compiles to different instructions.
It must now be a named fallback (or verify strictly). The ten Python 3.10
cases of I8's R3 stress audit are among them. The unedited functions listed as
controls must keep their strict verification. Inputs and outputs are compiled
and compared only, never imported or executed."""
import argparse
import collections
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'k66'))
import blockedit

SEEDS = {p.stem: p for p in (HERE / 'k52' / 'src').glob('*.py')}
SEEDS.update({p.stem: p for p in (HERE / 'k66' / 'src').glob('*.py')})


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    cases = json.loads((HERE / 'k66' / 'cases.json').read_text(encoding='utf-8'))
    if tag not in cases:
        print(tag, 'not applicable')
        return 0
    data = cases[tag]
    a.work.mkdir(parents=True, exist_ok=True)
    groups = collections.defaultdict(list)
    for seed, name, m in data['refuse']:
        groups[(seed, name)].append(tuple(m))
    for seed, name in data['verify']:
        groups[(seed, name)]
    failures, refused, verified = [], 0, 0
    controls = {(seed, name) for seed, name in data['verify']}
    texts = {}
    for (seed, name), muts in sorted(groups.items()):
        if seed not in texts:
            texts[seed] = dict(blockedit.functions(SEEDS[seed]))
        batch = [('none',)] + muts
        rows, status = blockedit.run_batch(a.driver.resolve(), a.work, 'k66_%s_%s' % (seed, name), name, texts[seed][name], batch)
        if status == 'does_not_compile':
            failures.append((seed, name, 'printed module does not compile'))
        got = {r['i']: r for r in rows}
        if len(got) != len(batch):
            failures.append((seed, name, 'edit no longer applies: %s' % [batch[i] for i in range(len(batch)) if i not in got]))
        control = got.get(0)
        if (seed, name) in controls and (not control or control['status'] != 'verified'):
            failures.append((seed, name, 'control lost strict verification: %s' % (control and control['reason'])))
        elif control and control['status'] in ('MISMATCH', 'driver_failed'):
            failures.append((seed, name, 'control: %s' % control['reason']))
        for i in range(1, len(batch)):
            row = got.get(i)
            if not row:
                continue
            if row['status'] in ('MISMATCH', 'driver_failed'):
                failures.append((seed, name, '%s accepted: %s' % (list(batch[i]), row['reason'])))
            elif row['status'] == 'verified':
                verified += 1
            else:
                refused += 1
    print(tag, 'cases', len(data['refuse']), 'refused', refused, 'verified', verified, 'controls', len(controls))
    for f in failures:
        print('FAIL', *f)
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

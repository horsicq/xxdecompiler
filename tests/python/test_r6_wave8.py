# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""R6 one-fact refusal tests for the wave-8 Python 3.6-3.9 proofs (K63, K64, K65). Compile only.

Every case in r6/cases.json is a real compiled function (or module) of the running interpreter,
edited in exactly one fact by r6/edits.py, for which the I9 driver printed structured source that
compiles to different code. Each must now end as a named fallback, or verify strictly. The
unedited functions listed as controls must keep their strict verification. Inputs and outputs are
compiled and compared only, never imported or executed."""
import argparse
import collections
import importlib.util
import json
import marshal
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'r6'))
import edits
import blockedit
import compare_code as oracle

SEEDS = {}
for folder in ('k63/sources', 'k64/sources', 'k65/sources', 'r6/src'):
    SEEDS.update({p.stem: p for p in (HERE / folder).glob('*.py')})


def as_edit(m):
    return tuple(tuple(x) if isinstance(x, list) else x for x in m)


def module_case(driver, work, seed, m, stem):
    root = blockedit.module(SEEDS[seed].read_text(encoding='utf-8'), SEEDS[seed].name)
    mutant = edits.apply(root, m)
    if mutant is None:
        return 'not applied', None
    pyc, out = work / (stem + '.pyc'), work / (stem + '.py')
    pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12 if edits.MINOR >= 7 else 8) + marshal.dumps(mutant))
    if out.exists():
        out.unlink()
    proc = subprocess.run([str(driver), str(pyc), str(out)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=300,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    if proc.returncode == 1 and proc.stderr.startswith(b'unit:'):
        return 'fallback', proc.stderr.decode('utf-8', 'replace').strip()
    if proc.returncode not in (0, 2):
        return 'driver_failed', proc.stderr[:300]
    unit = json.loads(proc.stdout.decode('utf-8'))
    try:
        candidate = compile(out.read_bytes(), '<r6>', 'exec', dont_inherit=True, optimize=0)
    except (SyntaxError, ValueError) as exc:
        return 'MISMATCH', 'does not compile: %s' % exc
    comparison = oracle.compare_objects(mutant, candidate, oracle.comparison_outcomes(mutant, unit))
    if comparison['status'] == 'mismatch':
        return 'MISMATCH', comparison['reason']
    if comparison['status'] == 'verified':
        return 'verified', None
    return 'fallback', [o['reason'] for o in unit['code_objects'] if o['reason']]


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    cases = json.loads((HERE / 'r6' / 'cases.json').read_text(encoding='utf-8'))
    if tag not in cases:
        print(tag, 'not applicable')
        return 0
    data = cases[tag]
    driver = a.driver.resolve()
    a.work.mkdir(parents=True, exist_ok=True)
    failures, refused, verified = [], 0, 0
    groups = collections.defaultdict(list)
    for seed, name, m in data['refuse']:
        groups[(seed, name)].append(as_edit(m))
    for seed, name in data['verify']:
        groups[(seed, name)]
    controls = {(seed, name) for seed, name in data['verify']}
    for (seed, name), muts in sorted(groups.items()):
        if name == '<module>':
            for k, m in enumerate([('none',)] + muts):
                status, why = module_case(driver, a.work, seed, m, 'r6_%s_module_%d' % (seed, k))
                if k == 0:
                    if (seed, name) in controls and status != 'verified':
                        failures.append((seed, name, 'control lost strict verification: %s' % (why,)))
                    continue
                if status in ('MISMATCH', 'driver_failed', 'not applied'):
                    failures.append((seed, name, '%s: %s %s' % (list(m), status, why)))
                elif status == 'verified':
                    verified += 1
                else:
                    refused += 1
            continue
        text = dict(blockedit.functions(SEEDS[seed]))[name]
        # Each edit runs beside its own control: an edit that changes the whole unit cannot hide another.
        for k, m in enumerate(muts or [None]):
            batch = [('none',)] + ([m] if m else [])
            rows, status = edits.run_batch(driver, a.work, 'r6_%s_%s_%d' % (seed, name, k), name, text, batch)
            if status == 'does_not_compile':
                failures.append((seed, name, 'printed module does not compile: %s' % (m,)))
            got = {r['i']: r for r in rows}
            control = got.get(0)
            if (seed, name) in controls and k == 0 and (not control or control['status'] != 'verified'):
                failures.append((seed, name, 'control lost strict verification: %s' % (control and control['reason'])))
            if not m:
                continue
            row = got.get(1)
            if not row:
                failures.append((seed, name, 'edit no longer applies: %s' % (m,)))
            elif row['status'] in ('MISMATCH', 'driver_failed'):
                failures.append((seed, name, '%s accepted: %s' % (list(m), row['reason'])))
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

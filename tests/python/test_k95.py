# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K95: real compiled 3.10-3.14 fixtures (compile only; nothing is imported or executed).

Every fixture under k95/ is Python source compiled by the running interpreter. The driver's output must pass the strict
comparator (compare_code): no mismatch and no output that does not compile. The functions listed in REQUIRED must
verify on the listed releases. The near-miss functions are guarded by the comparator: exit_layout binding and
lookup_legacy were accepted mismatches of the first K95 builds; chains in_range_explicit (3.12) and in_range_shared
(3.10, 3.12, 3.13) were accepted mismatches of I16. The per-release outcomes and printed sources are snapshots under
k95/expected/py3XX; --update-snapshots rewrites them."""
import argparse
import ctypes
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys

if sys.platform == 'win32':
    ctypes.windll.kernel32.SetErrorMode(ctypes.windll.kernel32.SetErrorMode(0) | 0x8003)
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle

FIXTURES = ('exit_layout', 'chains', 'copies', 'slices', 'chain_values', 'nested_chains')
ALL = ('py310', 'py311', 'py312', 'py313', 'py314')
# Functions that must verify, by release.
REQUIRED = {
    ('exit_layout', 'set_mode'): ALL, ('exit_layout', 'store'): ALL, ('exit_layout', 'control_two_values'): ALL,
    ('chains', 'in_range'): ALL, ('chains', 'in_range_explicit'): ALL, ('chains', 'in_range_shared'): ALL, ('chains', 'in_range_then'): ALL,
    ('chains', 'nested_range'): ALL, ('chains', 'range_raise'): ALL, ('chains', 'range_else'): ALL,
    ('chains', 'detach'): ALL, ('chains', 'checked'): ALL,
    ('copies', 'add_tag'): ('py311', 'py312', 'py313'), ('copies', 'report'): ('py311', 'py312', 'py313'),
    ('copies', 'explicit_tag'): ALL,
    ('slices', 'prefix_end'): ALL, ('slices', 'strip_tail'): ALL, ('slices', 'common'): ALL,
    ('slices', 'control_index'): ALL,
    ('chain_values', 'is_scalar'): ALL, ('chain_values', 'is_hex'): ALL, ('chain_values', 'ranged'): ALL,
    ('chain_values', 'stored'): ALL, ('chain_values', 'nested'): ALL, ('chain_values', 'control_first'): ALL,
    ('nested_chains', 'nested'): ALL, ('nested_chains', 'conjunction'): ALL, ('nested_chains', 'three_terms'): ALL,
    ('nested_chains', 'in_loop'): ALL, ('nested_chains', 'in_while'): ALL, ('nested_chains', 'elif_arm'): ALL,
}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    seen = {k for k in REQUIRED}
    a.work.mkdir(parents=True, exist_ok=True)
    expected_dir = HERE / 'k95' / 'expected' / tag
    failures, cases = [], {}
    for name in FIXTURES:
        src = HERE / 'k95' / (name + '.py')
        code = compile(src.read_bytes(), name + '.py', 'exec', dont_inherit=True, optimize=0)
        pyc, out = a.work / (name + '.pyc'), a.work / (name + '.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code))
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(out)], capture_output=True, timeout=120,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        if proc.returncode not in (0, 2):
            failures.append('%s: driver exit %s' % (name, proc.returncode))
            continue
        unit = json.loads(proc.stdout)
        if unit['structured']:
            result = oracle.compare_paths(pyc, out, flags=code.co_flags & 0x1fe0000, unit=unit)
        else:
            compile(out.read_bytes(), name + '.py', 'exec', dont_inherit=True, optimize=0)
            result = dict(status='incomplete', code_objects=[])
        if result['status'] not in ('verified', 'incomplete'):
            failures.append('%s: comparator status %s: %s' % (name, result['status'], str(result.get('reason'))[:300]))
        verified = {v['path'] for v in result.get('code_objects', []) if v['status'] == 'verified'}
        paths = list(oracle.comparison_outcomes(code, unit))
        rows = []
        for i, obj in enumerate(unit['code_objects']):
            ok = obj['outcome'] == 'structured' and i < len(paths) and paths[i] in verified
            rows.append([obj['qualified_name'], 'verified' if ok else obj['outcome'], '' if ok else obj['reason']])
            if tag in REQUIRED.get((name, obj['qualified_name']), ()) and not ok:
                failures.append('%s: %s is not verified: %s' % (name, obj['qualified_name'], obj['reason']))
        cases[name] = rows
        text = out.read_text(encoding='utf-8')
        snapshot = expected_dir / (name + '.py')
        if a.update_snapshots:
            expected_dir.mkdir(parents=True, exist_ok=True)
            snapshot.write_text(text, encoding='utf-8', newline='\n')
        elif not snapshot.exists() or snapshot.read_text(encoding='utf-8') != text:
            failures.append('%s: printed source differs from %s' % (name, snapshot))
    for name, rows in cases.items():
        for row in rows:
            seen.discard((name, row[0]))
    for missing in sorted(seen):
        failures.append('%s: %s is not a code object' % missing)
    listing = expected_dir / 'cases.json'
    if a.update_snapshots:
        listing.write_text(json.dumps(cases, indent=1) + '\n', encoding='utf-8', newline='\n')
    elif not listing.exists() or json.loads(listing.read_text(encoding='utf-8')) != cases:
        failures.append('outcomes differ from %s' % listing)
    total = sum(len(v) for v in cases.values())
    done = sum(r[1] == 'verified' for v in cases.values() for r in v)
    print('%s: %d fixtures, %d/%d code objects verified, %d failures' % (tag, len(cases), done, total, len(failures)))
    for f in failures:
        print('FAIL', f)
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

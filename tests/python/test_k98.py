# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K98: real compiled 3.10-3.14 fixtures (compile only; nothing is imported or executed).

Every fixture under k98/ is Python source compiled by the running interpreter. The driver's output must pass the strict
comparator (compare_code): no mismatch and no output that does not compile on any release. On 3.14 the VERIFY
functions must verify (a large constant table within the work budget, chained comparisons and negated decisions before
a copied exit, borrowed loads after copied exits, inlined comprehension restores and try statements whose last handler
is bare or whose handlers partly exit) and every REFUSE function, a near miss that differs from a verified one in one
fact, must stay a fallback with the given reason. The per-release outcomes and printed sources are snapshots under
k98/expected/py3XX; --update-snapshots rewrites them."""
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

FIXTURES = ('pool', 'pool_fold', 'chains', 'borrow_exits')
# 3.14: functions (last name component) that must verify.
VERIFY = {
    'pool': ('<module>',),
    'chains': ('item', 'params', 'params_kept'),
    'borrow_exits': ('resolve', 'pick', 'prune', 'keep', 'close', 'cancel', 'finish', 'resolve_try', 'resolve_line',
                     'prune_line'),
}
# 3.14 near misses: one fact differs from a VERIFY function; they stay refused.
REFUSE = {
    # pool with one more statement holding a folded shift: the fold keeps optimizer history in the table order.
    ('pool_fold', '<module>'): 'name/local/constant table order',
    # item with a second chained comparison joined by and: no recovered decision shape.
    ('chains', 'cell'): 'conditional value/stack merge',
    # item's chained comparison as a while test: no recovered decision shape.
    ('chains', 'scan'): 'conditional value/stack merge',
    # close/cancel with an else suite: the K98 try cut excludes else suites.
    ('borrow_exits', 'finish_else'): 'borrowed-load flags disagree',
    # close with a finally suite: the K98 try cut excludes finally suites (the finally proof refuses first).
    ('borrow_exits', 'close_finally'): 'finally copy effects',
}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    a.work.mkdir(parents=True, exist_ok=True)
    expected_dir = HERE / 'k98' / 'expected' / tag
    failures, cases = [], {}
    for name in FIXTURES:
        src = HERE / 'k98' / (name + '.py')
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
        cases[name] = rows
        text = out.read_text(encoding='utf-8')
        if tag == 'py314':
            last = {}
            for row in rows:
                last.setdefault(row[0].split('.')[-1], row)
            for function in VERIFY.get(name, ()):
                if last.get(function, [None, None])[1] != 'verified':
                    failures.append('%s: %s is not verified on 3.14: %s' % (name, function, last.get(function)))
            for (fixture, function), reason in REFUSE.items():
                row = last.get(function) if fixture == name else None
                if fixture == name and (not row or row[1] != 'fallback' or reason not in row[2]):
                    failures.append('%s: %s is not refused with %r: %s' % (name, function, reason, row))
        snapshot = expected_dir / (name + '.py')
        if a.update_snapshots:
            expected_dir.mkdir(parents=True, exist_ok=True)
            snapshot.write_text(text, encoding='utf-8', newline='\n')
        elif not snapshot.exists() or snapshot.read_text(encoding='utf-8') != text:
            failures.append('%s: printed source differs from %s' % (name, snapshot))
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

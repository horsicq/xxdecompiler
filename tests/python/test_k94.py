# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K94: real compiled 3.10-3.14 fixtures (compile only; nothing is imported or executed).

Every fixture under k94/ is Python source compiled by the running interpreter. The driver's output must pass the strict
comparator (compare_code): no mismatch and no output that does not compile on any release. On 3.14 the VERIFY
functions must verify (3.14 top-tested loops around try suites, borrowed loads after try suites whose statements hold
absorbed nodes, generator expression filter lines, comprehension restores) and every REFUSE function, a near miss
that differs from a verified one in one fact, must stay a fallback with the given reason. The per-release outcomes and
printed sources are snapshots under k94/expected/py3XX; --update-snapshots rewrites them."""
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

FIXTURES = ('loop_tries', 'borrow_cuts', 'gen_lines')
# 3.14: functions (last name component) that must verify.
VERIFY = {
    'loop_tries': ('skip_bad', 'after_listing', 'poll'),
    'borrow_cuts': ('describe', 'width', 'check', 'tail', 'walk', 'lookup', 'exists', 'spawn'),
    'gen_lines': ('present', 'chained', 'one_line', 'restore', 'record'),
}
# 3.14 near misses: one fact differs from a VERIFY function; they stay refused.
REFUSE = {
    # poll as a generator: the K94 loop admission excludes generator code.
    ('loop_tries', 'gen_poll'): 'control-flow region over exception-protected',
    # spawn with the call split over two lines: one fused pair fewer than the printed layout.
    ('borrow_cuts', 'spawn_lines'): 'borrowed-load flags disagree',
    # present with a second filter: the filter-line proof needs one loop and one test.
    ('gen_lines', 'two_filters'): 'stack/creation-site shape',
}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    a.work.mkdir(parents=True, exist_ok=True)
    expected_dir = HERE / 'k94' / 'expected' / tag
    failures, cases = [], {}
    for name in FIXTURES:
        src = HERE / 'k94' / (name + '.py')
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

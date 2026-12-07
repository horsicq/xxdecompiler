# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I13 required no-crash inputs (compile only; the inputs are data, never executed).

Each pyc under i13/crash once made a driver read NULL region tables of a code
object whose graph was not reducible (py_tail_condition -> loop_header):
- py38_parse_width_150.pyc: 3.8 batch of edited `parse_width` copies
  (open_spans/src/plain_statements.py), an irreducible child function;
- py310_route_pairs_kind14.pyc: K79 round 2's base crash (3.10, SETUP_FINALLY
  respelled SETUP_ASYNC_WITH in a try inside a loop).
The driver runs with SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX)
set in this process (inherited), so a crash ends with its exception code and
never opens a dialog. Required: exit 0 or 2 with a valid unit report, and every
code object of the crashing shape reported (structured, fallback or failed).
Only the inputs whose magic matches the running interpreter are judged; the
oracle comparison is recorded for information.
"""
import argparse
import ctypes
import importlib.util
import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle  # noqa: E402

CRASHES = {
    'py38_parse_width_150.pyc': (3, 8),
    'py310_route_pairs_kind14.pyc': (3, 10),
}


def suppress_dialogs():
    if sys.platform == 'win32':
        kernel = ctypes.windll.kernel32
        kernel.SetErrorMode(kernel.SetErrorMode(0) | 0x0001 | 0x0002 | 0x8000)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    suppress_dialogs()
    failures, records, judged = [], [], 0
    for name, release in sorted(CRASHES.items()):
        pyc = HERE / 'i13' / 'crash' / name
        data = pyc.read_bytes()
        if sys.version_info[:2] != release:
            continue
        if data[:4] != importlib.util.MAGIC_NUMBER:
            failures.append((name, 'magic differs from the running interpreter'))
            continue
        judged += 1
        source = a.work / (pyc.stem + '.py')
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(source)], capture_output=True, timeout=300,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        row = dict(input=name, rc=proc.returncode & 0xFFFFFFFF, stderr=proc.stderr[-2000:].decode('utf-8', 'replace'))
        if proc.returncode not in (0, 2):
            failures.append((name, 'driver exit 0x%08X' % (proc.returncode & 0xFFFFFFFF)))
            records.append(row)
            continue
        try:
            unit = json.loads(proc.stdout)
            outcomes = [o['outcome'] for o in unit['code_objects']]
        except (ValueError, KeyError, TypeError) as exc:
            failures.append((name, 'invalid unit report: %s' % exc))
            records.append(row)
            continue
        if not outcomes or any(o not in ('structured', 'fallback', 'failed') for o in outcomes):
            failures.append((name, 'unexpected outcomes'))
        row.update(objects=len(outcomes), structured=outcomes.count('structured'),
                   fallback=outcomes.count('fallback'), failed=outcomes.count('failed'))
        if unit.get('structured') and source.exists():
            result = oracle.compare_paths(pyc, source, unit=unit)
            row.update(oracle=result.get('status'),
                       mismatched=sum(r.get('status') == 'mismatch' for r in result.get('code_objects', [])))
        records.append(row)
    (a.work / 'i13.json').write_text(json.dumps(dict(records=records, failures=failures), indent=2) + '\n', encoding='utf-8')
    for r in records:
        print(json.dumps(r))
    print('judged', judged, 'failures', len(failures))
    for f in failures:
        print('FAIL', f)
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

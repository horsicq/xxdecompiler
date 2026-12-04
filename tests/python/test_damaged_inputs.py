# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Regression tests for damaged pyc inputs (job K27).

damaged_regressions.json stores, per defect found by the damaged-pyc generator,
the smallest triggering file as hex and what the fixed library must do with it:
the listed code objects (unit order indices, or all, "*") are not structured, and a code-object
reason or the open/unit diagnostic contains the expected text. Every case also
checks that the process ends normally (exit 0, 1 or 2) within the time limit.
The files are only given to our own executables; nothing is executed, imported
or compiled here.
"""
import argparse
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent


def last_json(text):
    for line in reversed(text.decode('utf-8', 'replace').splitlines()):
        if line.startswith('{'):
            return json.loads(line)
    return None


def check(case, unit, stderr, name):
    problems = []
    if unit is None:
        if case['reason'] not in stderr:
            problems.append('%s: no report and diagnostic %r lacks %r' % (name, stderr[-300:], case['reason']))
        return problems
    objects = unit.get('code_objects', [])
    structured = {o['qualified_name'] for o in objects if o['outcome'] == 'structured'}
    refused = case['refused']
    if refused == '*':
        if structured:
            problems.append('%s: structured objects %s' % (name, sorted(structured)))
    else:
        for index in refused:
            if index >= len(objects) or objects[index]['outcome'] == 'structured':
                problems.append('%s: code object %d is structured or missing' % (name, index))
    if case['reason'] and not any(case['reason'] in o.get('reason', '') for o in objects) and case['reason'] not in stderr:
        problems.append('%s: no reason contains %r' % (name, case['reason']))
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path, help='xxdecompiler_python_source_driver')
    parser.add_argument('--console', type=Path, help='optional console (cxdecompiler or xxdecompile) for the same checks')
    parser.add_argument('--work', required=True, type=Path)
    parser.add_argument('--timeout', type=float, default=30.0)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    cases = json.loads((HERE / 'damaged_regressions.json').read_text(encoding='utf-8'))['cases']
    failures = []
    for case in cases:
        data = bytes.fromhex(case['hex'])
        pyc = args.work / (case['name'] + '.pyc')
        pyc.write_bytes(data)
        runs = [('library', [str(args.driver), str(pyc), str(args.work / (case['name'] + '.py'))])]
        if args.console:
            runs.append(('console', [str(args.console), str(pyc), '--syntax', 'source', '--report', '--output',
                                     str(args.work / (case['name'] + '.console.py'))]))
        for name, command in runs:
            try:
                proc = subprocess.run(command, capture_output=True, timeout=args.timeout)
            except subprocess.TimeoutExpired:
                failures.append('%s %s: timeout' % (case['name'], name))
                continue
            if proc.returncode not in (0, 1, 2):
                failures.append('%s %s: exit code %#x' % (case['name'], name, proc.returncode & 0xffffffff))
                continue
            unit = last_json(proc.stdout) if proc.returncode in (0, 2) else None
            failures += ['%s %s' % (case['name'], p) for p in check(case, unit, proc.stderr.decode('utf-8', 'replace'), name)]
    print('damaged regressions: %d cases, %d failures' % (len(cases), len(failures)))
    for failure in failures:
        print('FAIL', failure)
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())

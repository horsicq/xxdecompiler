# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K91: real compiled 3.10-3.14 fixtures (compile only; nothing is imported or executed).

Every fixture under k91/ is Python source compiled by the running interpreter. The driver's output must pass the strict
comparator (compare_code): no mismatch and no output that does not compile on any release. On 3.14 every code object
of every fixture must verify, and the named functions must be printed with the spelling K91 proves (the control
functions keep the other spelling). The per-release outcomes and printed sources are snapshots under
k91/expected/py3XX; --update-snapshots rewrites them."""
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

FIXTURES = ('exit_spellings', 'late_folds', 'suspensions', 'borrow_layout')
# 3.14: text that must appear in the printed function (the spelling K91 selects), or must not ('!' prefix).
SPELLINGS = {
    ('exit_spellings', 'drop_entry'): ['else:', '!return None'],
    ('exit_spellings', 'ensure'): ['elif ', '!return None'],
    ('exit_spellings', 'flip'): ['else:'],
    ('exit_spellings', 'set_level'): [' if level is not None else '],
    ('exit_spellings', 'set_tag'): [' if parser.depth == 0 else '],
    ('exit_spellings', 'explicit_returns'): ['return None', 'return 1'],
    ('exit_spellings', 'two_values'): ["return 'closed'", "return 'queued'"],
    ('exit_spellings', 'poll'): ['while 1:'],
    ('exit_spellings', 'forever'): ['while True:'],
    ('late_folds', 'report'): ["('-' * 40)"],
    ('late_folds', 'bounded'): ['(1 << 64)', '(15 / 16)'],
    ('late_folds', 'literals'): ["'----'", '65536', '0.5'],
    ('borrow_layout', 'blank'): [" if value == 'unknown' else value"],
    ('borrow_layout', 'prefer'): [' if value is None else value'],
    ('borrow_layout', 'two_statements'): ['return other', 'return 1', '! else '],
    ('borrow_layout', 'mailboxes'): ['\n     if '],
    ('borrow_layout', 'names'): ['\n     for '],
    ('borrow_layout', 'one_line'): ['!\n     if ', '!\n     for '],
}


def function_text(source, name):
    lines = source.splitlines()
    for i, line in enumerate(lines):
        if line.startswith(('def %s(' % name, 'async def %s(' % name)):
            end = i + 1
            while end < len(lines) and (lines[end].startswith((' ', '\t')) or not lines[end].strip()):
                end += 1
            return '\n'.join(lines[i:end])
    return None


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    a.work.mkdir(parents=True, exist_ok=True)
    expected_dir = HERE / 'k91' / 'expected' / tag
    failures, cases = [], {}
    for name in FIXTURES:
        src = HERE / 'k91' / (name + '.py')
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
            if tag == 'py314' and not ok:
                failures.append('%s: %s is not verified on 3.14: %s' % (name, obj['qualified_name'], obj['reason']))
        cases[name] = rows
        text = out.read_text(encoding='utf-8')
        if tag == 'py314':
            for (fixture, function), needles in SPELLINGS.items():
                if fixture != name:
                    continue
                body = function_text(text, function)
                if body is None:
                    failures.append('%s: %s is not printed' % (name, function))
                    continue
                for needle in needles:
                    absent = needle.startswith('!')
                    if (needle.lstrip('!') in body) == absent:
                        failures.append('%s: %s %s %r' % (name, function, 'must not contain' if absent else 'must contain', needle.lstrip('!')))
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

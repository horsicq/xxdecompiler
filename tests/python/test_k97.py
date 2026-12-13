# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K97: real compiled 3.10-3.13 fixtures (compile only; nothing is imported or executed).

Every fixture under k97/ is Python source compiled by the running interpreter. The driver's output must pass the strict
comparator (compare_code): no mismatch and no output that does not compile. The functions listed in REQUIRED must
verify on the listed releases. The functions listed in REFUSED are one-fact near misses of the K97 rules: they must stay
fallback with the listed reason on the listed releases. EDIT_REFUSED lists one-fact edits of verified fixture
functions (k76/edits.py, applied to the compiled function) that must be refused. The per-release outcomes and printed sources are snapshots under
k97/expected/py3XX; --update-snapshots rewrites them."""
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
sys.path.insert(0, str(HERE / 'k76'))
import edits as E

FIXTURES = ('loop_joins', 'forever_try', 'protected_exits', 'loop_returns', 'await_tails', 'near_misses', 'explicit_returns')
ALL = ('py310', 'py311', 'py312', 'py313')
OLD = ('py310', 'py311')
NEW = ('py312', 'py313')
# Functions that must verify, by release.
REQUIRED = {
    ('loop_joins', 'visit'): ALL, ('loop_joins', 'settle'): ALL, ('loop_joins', 'drain'): ALL, ('loop_joins', 'collect'): ALL,
    ('forever_try', 'serve'): ('py311', 'py312', 'py313'), ('forever_try', 'poll'): ALL, ('forever_try', 'read_all'): ('py311',),
    ('protected_exits', 'close'): ALL, ('protected_exits', 'feed'): ALL, ('protected_exits', 'release'): ALL,
    ('protected_exits', 'shutdown'): ALL,
    ('loop_returns', 'first_match'): ALL, ('loop_returns', 'first_ready'): ALL,  # K100: first_match verified on 3.12/3.13 ('loop_returns', 'lookup'): OLD,
    ('loop_returns', 'find_line'): ALL,
    ('await_tails', 'feed_input'): ALL, ('await_tails', 'notify'): ALL, ('await_tails', 'refresh'): ALL,
    ('await_tails', 'stream'): ALL,
    ('near_misses', 'break_in_handler'): ALL, ('near_misses', 'tests_after_try'): NEW,
    ('near_misses', 'try_finally_after_tests'): NEW,
    ('near_misses', 'read_zones'): ('py311', 'py312', 'py313'),  # a with's covered exit is not a try exit
    # an explicit return None after the try (3.12 marks its line with a NOP; K97 marked return)
    ('explicit_returns', 'explicit_none'): ALL, ('explicit_returns', 'bare_return'): ALL,
    ('explicit_returns', 'no_loop'): ALL, ('explicit_returns', 'loop_no_return'): ALL,
}
# One-fact near misses: (releases, reason prefix) of the refusal that must stay.
REFUSED = {
    # the iterator pop is under a with statement, not a try (K97 for-return)
    ('near_misses', 'return_in_with'): (ALL, 'stack/creation-site shape is not safely representable'),
    # two iterators are popped: the loop has a parent loop (K97 for-return)
    ('near_misses', 'return_from_inner_loop'): (ALL, 'stack/creation-site shape is not safely representable'),
    # the redirected tests follow the protected code (K97 clone revalidation)
    ('near_misses', 'tests_after_try'): (OLD, 'control-flow region over exception-protected'),
    # the try has a finally suite instead of a handler (implicit-return spelling)
    ('near_misses', 'try_finally_after_tests'): (OLD, 'redirected terminal exit copies need the implicit-return spelling'),
    # K100: 3.12+ leave the loop's false-edge jump outside the exception table; an explicit `continue` spelling would
    # be covered, so the uncovered jump proves the positive suite (py_k100_positive) and first_match now verifies.
}
# One-fact edits that must be refused: (fixture, function, edit, releases, reason prefix).
EDIT_REFUSED = (
    # the first entry deleted: the handler's entry then covers the loop's jump back to the header, which leaves the
    # protected body (the compiler ends a try's protection before that jump); K97 covered-exit rule
    ('forever_try', 'poll', ('exc_del', 0), ('py311', 'py312', 'py313'), 'try entry covers the jump that leaves its protected body'),
    # K97 marked return (3.12): without a line table, or with the NOP before the return covered by the try's entry, the
    # NOP is no proof of an explicit return after the try; both were accepted mismatches before the refusal
    ('explicit_returns', 'explicit_none', ('nolines',), ('py312',), 'return after a line-marker NOP has no line proof'),
    ('explicit_returns', 'loop_no_return', ('exc_end', 0, 1), ('py312',), 'return after a line-marker NOP has no line proof'),
)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    seen = {k for k in REQUIRED} | {k for k in REFUSED}
    a.work.mkdir(parents=True, exist_ok=True)
    expected_dir = HERE / 'k97' / 'expected' / tag
    failures, cases = [], {}
    for name in FIXTURES:
        src = HERE / 'k97' / (name + '.py')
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
            refused = REFUSED.get((name, obj['qualified_name']))
            if refused and tag in refused[0] and (obj['outcome'] == 'structured' or not (obj['reason'] or '').startswith(refused[1])):
                failures.append('%s: %s is not refused with "%s": %s %s' % (name, obj['qualified_name'], refused[1], obj['outcome'], obj['reason']))
        cases[name] = rows
        text = out.read_text(encoding='utf-8')
        snapshot = expected_dir / (name + '.py')
        if a.update_snapshots:
            expected_dir.mkdir(parents=True, exist_ok=True)
            snapshot.write_text(text, encoding='utf-8', newline='\n')
        elif not snapshot.exists() or snapshot.read_text(encoding='utf-8') != text:
            failures.append('%s: printed source differs from %s' % (name, snapshot))
    for fixture, function, edit, releases, reason in EDIT_REFUSED:
        if tag not in releases:
            continue
        texts = dict(E.functions(HERE / 'k97' / (fixture + '.py')))
        got, status = E.run_batch(a.driver.resolve(), a.work, 'refuse_%s_%s' % (fixture, function), function,
                                  texts[function], [edit], False)
        if status == 'does_not_compile' or len(got) != 1:
            failures.append('%s.%s %s: no judged copy (%s)' % (fixture, function, edit, status))
        elif got[0]['status'] not in ('fallback', 'failed') or not str(got[0].get('reason', '')).startswith(reason):
            failures.append('%s.%s %s is not refused with "%s": %s' % (fixture, function, edit, reason, got[0]))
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

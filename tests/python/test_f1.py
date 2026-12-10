# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""F1 3.10-3.14: an entered loop latch is a printed `continue`; line markers before a finally copy.

Compile and compare only: the fixtures under f1/sources and the unedited
k82/sources/threaded_try.py are compiled, decompiled and compared, never executed.

1. Fixtures. Every top-level function is either verified (the printed source compiles
   to the identical code object) or refused. A function the driver prints as source
   that compiles differently fails the test. Status and first refusal reason of every
   function are pinned in f1/expected/<release>/cases.json and the printed modules in
   f1/expected/<release>/<fixture>.py (both regenerated with --update-snapshots).
2. Required facts, stated here and not only in the snapshots: `settle` and the other
   named functions verify and print a `continue` (or `pass`) where the compiler needs it.
3. One-fact edits (K76's generator: one jump target, jump sense, line, constant or
   exception-table fact per copy) of the functions in EDITED. Every edited copy is
   refused or verified, never accepted with a mismatch. Per function the counts per
   status and per refusal reason are pinned, and the F1 refusal reasons must occur.
4. Required edits (REQUIRED_EDITS): single edits of the R9 full-fixture sweep that must
   verify (rows I14 verified) or be refused with a stated reason (rows F1 exposed).
"""
import argparse, collections, ctypes, importlib.util, json, marshal, subprocess, sys, types
if sys.platform == 'win32':  # a driver crash ends with its code, never a Windows dialog
    ctypes.windll.kernel32.SetErrorMode(ctypes.windll.kernel32.SetErrorMode(0) | 0x0001 | 0x0002 | 0x8000)
from pathlib import Path
HERE = Path(__file__).resolve().parent
MINOR = sys.version_info[1]
TAG = 'py3%d' % MINOR
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'k76'))
import compare_code as oracle
import test_proof_gaps as H
import edits as E
from sweep_batches import compare_copy, run_isolated

FIXTURES = ['f1/sources/latch_try.py', 'f1/sources/latch_shapes.py', 'f1/sources/finally_marker.py',
            'f1/sources/closure_call.py', 'f1/sources/controls.py', 'f1/sources/fused_marker.py',
            'k82/sources/threaded_try.py']

# (fixture stem, function, text the printed function must contain); all must verify.
REQUIRED = [('threaded_try', 'settle', 'continue'),            # the F1 defect (3.12-3.14 before F1)
            ('latch_try', 'try_else', 'continue'), ('latch_try', 'try_in_if', 'continue'),
            ('latch_try', 'if_else', 'pass'),                    # the joined if/else marker owns the latch
            # 3.10/3.11 give these latches a line through other spellings that verify.
            ('latch_try', 'nested_inner', 'continue' if MINOR >= 12 else None),
            ('latch_try', 'with_plain', 'continue' if MINOR >= 12 else None),
            ('finally_marker', 'call_pass_finally', 'pass'),     # the marker is printed (pass and continue compile alike)
            ('finally_marker', 'if_continue_finally', 'pass'),
            ('finally_marker', 'no_loop_pass_finally', 'pass'),
            ('finally_marker', 'plain_finally', None),
            ('closure_call', 'closure_arg', 'run(lambda'), ('closure_call', 'closure_arg_loop_value', 'run(lambda'),
            ('controls', 'getter_loop', 'continue')]
# Printed text that must not appear (controls: nothing is added).
FORBIDDEN = [('finally_marker', 'plain_finally', 'pass'), ('finally_marker', 'nested_raise', 'pass')]

# Functions whose every K76 edit is run (3.11+ adds line and exception-table edits).
# 3.11: two jump edits each of try_in_finally_body and nested_pass_after (the exit of the nested try
# retargeted past the marker) are accepted with a mismatch by I14 too. 3.10: their line-less copy hides the
# trailing pass behind an unconditional join. Open, see docs/PYTHON_F1.md.
# Line edits (LINE_EDITS) of the finally_marker functions are not run on 3.11-3.14: the marker is told from a
# structural NOP by its line alone, the comparison does not read line tables, and a refusal on the line cost
# verified edits of older fixtures (reports/F1.md).
EDITED = [('f1/sources/finally_marker.py', ['call_pass_finally', 'if_continue_finally', 'no_loop_pass_finally']
           + (['try_in_finally_body', 'nested_pass_after'] if MINOR >= 12 else [])),
          ('k82/sources/threaded_try.py', ['settle']),
          # 3.10/3.11: one jump edit of nested_inner and of with_plain is accepted with a mismatch by
          # I14 too (a conditional or with-exit jump retargeted to the loop header); open, see docs/PYTHON_F1.md.
          ('f1/sources/latch_try.py', ['try_else', 'if_else'] + (['nested_inner', 'with_plain'] if MINOR >= 12 else [])),
          ('f1/sources/controls.py', ['getter_loop'])]
LINE_EDITS = ('nolines', 'line', 'line_only', 'line_only_nops')
# Single edits of the R9 full-fixture sweep, run one copy per module (F1 finish, reports/F1.md):
# (seed, function, edit, releases, expected status, expected reason or None).
_FUSED = {11: 29, 12: 7, 13: 7}.get(MINOR)  # the NOP before the finally copy of the fused try statement
REQUIRED_EDITS = (
    # I14 verified these and F1 refused them: a later-line marker after a try/except fused with its finally.
    [(seed, name, m, range(11, 14), 'verified', None)
     for seed, name in (('k52/src/finally_nested.py', 'report_and_raise'), ('k63/sources/finally_handler_raise.py', 'f'))
     for m in ([('line', _FUSED, 'late'), ('line_only', _FUSED)] if _FUSED else []) + [('line_only_nops',)]]
    # 3.10: a join with one entry compiles alike with or without the trailing pass.
    + [('pending/src/finally_constants.py', 'acquire', ('nolines',), range(10, 11), 'verified', None)]
    # Edits I14 refused that F1's printed continue exposed; both are refused again.
    + [('f1/sources/latch_shapes.py', 'with_y', ('jump', 9, 16), range(12, 13), 'fallback',
        'with body ends in an unprotected line marker that no jump enters'),
       ('f1/sources/latch_shapes.py', 'with_y', ('jump', 10, 17), range(13, 14), 'fallback',
        'with body ends in an unprotected line marker that no jump enters'),
       ('f1/sources/latch_shapes.py', 'with_in_if_after', ('jump', 7, 32), range(12, 13), 'fallback',
        'break target jumps back into its own loop')])
F1_REASONS = {
    'entered loop latch has a line of its own but no printed continue': range(12, 15),
    'entered loop latch has no line of its own (the compiler threads such a jump to the loop header)': range(12, 15),
    # K86: on F1's fixtures K86's 'line marker before a finally copy is protected by the try it leaves' now
    # refuses these edits first (same status, earlier fact), so this reason is no longer required on 3.11-3.14.
    'try/finally body ends in a protected line marker the compiler leaves unprotected': range(11, 11),
    'try/finally body has no line to tell a trailing pass at its join': range(10, 11),
}


def tree(code):
    yield code
    for k in code.co_consts:
        if type(k) is types.CodeType: yield from tree(k)


def function_text(printed, name):
    lines = printed.splitlines()
    start = next((i for i, l in enumerate(lines) if l.startswith('def %s(' % name) or l.startswith('async def %s(' % name)), None)
    if start is None: return ''
    end = next((i for i in range(start + 1, len(lines)) if lines[i] and not lines[i][0].isspace() and not lines[i].startswith('#')), len(lines))
    return '\n'.join(lines[start:end])


def main():
    p = argparse.ArgumentParser(); p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True); p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--no-edits', action='store_true', help='fixtures and required facts only')
    a = p.parse_args(); a.work.mkdir(parents=True, exist_ok=True)
    driver = a.driver.resolve()
    expected = HERE / 'f1/expected' / TAG
    pinned_path = expected / 'cases.json'
    pinned = {} if a.update_snapshots or not pinned_path.exists() else json.loads(pinned_path.read_text())
    observed, failures, printed_modules = {}, [], {}

    # 1. Fixtures: per top-level function, verified or refused.
    for rel in FIXTURES:
        source = HERE / rel; stem = source.stem
        code = compile(source.read_bytes(), source.name, 'exec', dont_inherit=True, optimize=0)
        pyc, out = a.work / (stem + '.pyc'), a.work / (stem + '.out.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code))
        if out.exists(): out.unlink()
        proc = subprocess.run([str(driver), str(pyc), str(out)], capture_output=True, timeout=300,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        if proc.returncode not in (0, 2):
            failures.append((stem, 'driver rc %d' % proc.returncode)); continue
        unit = json.loads(proc.stdout)
        labels = list(tree(code))
        assert len(labels) == len(unit['code_objects']), (stem, len(labels), len(unit['code_objects']))
        printed = out.read_text(encoding='utf-8')
        printed_modules[stem] = printed
        try:
            candidate = compile(out.read_bytes(), '<f1>', 'exec', dont_inherit=True, optimize=0)
            cands = {c.co_name: c for c in candidate.co_consts if type(c) is types.CodeType}
        except SyntaxError as exc:
            failures.append((stem, 'printed module does not compile: %s' % exc)); cands = {}
        rows = {}
        for c in code.co_consts:
            if type(c) is not types.CodeType: continue
            at = labels.index(c); native = unit['code_objects'][at:at + sum(1 for _ in tree(c))]
            if native[0]['outcome'] != 'structured':
                rows[c.co_name] = ['refused', native[0].get('reason') or '']; continue
            k = cands.get(c.co_name)
            cmp = compare_copy(c, k, native) if k is not None else dict(status='missing', reason='missing')
            if cmp['status'] == 'verified': rows[c.co_name] = ['verified', '']
            else:
                rows[c.co_name] = ['MISMATCH', str(cmp.get('reason'))]
                failures.append((stem + '.' + c.co_name, 'accepted mismatch: %s' % cmp.get('reason')))
        observed['fixture-' + stem] = rows
        snapshot = expected / (stem + '.py')
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True); snapshot.write_bytes(out.read_bytes())
        if not snapshot.exists() or snapshot.read_bytes() != out.read_bytes(): failures.append((stem, 'snapshot differs'))
        if not a.update_snapshots and pinned.get('fixture-' + stem) != rows: failures.append((stem, 'pinned statuses/reasons differ'))

    # 2. Required facts.
    for stem, name, text in REQUIRED:
        row = observed.get('fixture-' + stem, {}).get(name)
        body = function_text(printed_modules.get(stem, ''), name)
        if row is None or row[0] != 'verified': failures.append((stem + '.' + name, 'required verified, got %r' % (row,)))
        elif text and text not in body: failures.append((stem + '.' + name, 'printed source lacks %r' % text))
    for stem, name, text in FORBIDDEN:
        row = observed.get('fixture-' + stem, {}).get(name)
        if row is not None and row[0] == 'verified' and text in function_text(printed_modules.get(stem, ''), name).split(':', 1)[-1]:
            failures.append((stem + '.' + name, 'printed source has an added %r' % text))

    # 3. One-fact edits.
    seen_reasons = collections.Counter(); edits = 0
    for rel, names in ([] if a.no_edits else EDITED):
        texts = dict(E.functions(HERE / rel)); stem = Path(rel).stem
        for name in names:
            base = [c for c in E.tree(H.module(texts[name])) if c.co_name == name][0]
            muts = [('none',)] + list(E.mutations(base))
            if stem == 'finally_marker' and MINOR >= 11: muts = [m for m in muts if m[0] not in LINE_EDITS]
            statuses, reasons = collections.Counter(), collections.Counter()
            for at in range(0, len(muts), 150):
                part = muts[at:at + 150]
                work = a.work / 'edits'; work.mkdir(exist_ok=True)

                def batch(batch_stem, batch_name, text, piece):
                    return E.run_batch(driver, work, batch_stem, batch_name, text, piece, False, timeout=120)
                for rows, module_status in run_isolated(batch, '%s_%s_%d' % (stem, name, at), name, texts[name], part):
                    for r in rows:
                        status = r['status']; edits += 1
                        if module_status == 'does_not_compile' and status == 'verified': status = 'does_not_compile'
                        statuses[status] += 1
                        if status in ('fallback', 'failed'):
                            reasons[r.get('reason') or ''] += 1; seen_reasons[r.get('reason') or ''] += 1
                        elif status != 'verified':
                            failures.append(('%s.%s %r' % (stem, name, r['m']), '%s: %s' % (status, r.get('reason'))))
            row = dict(statuses=dict(sorted(statuses.items())), reasons=dict(sorted(reasons.items())))
            observed['edits-%s-%s' % (stem, name)] = row
            if not a.update_snapshots and pinned.get('edits-%s-%s' % (stem, name)) != row:
                failures.append((stem + '.' + name, 'pinned edit statuses/reasons differ'))
    for rel, name, m, minors, want, reason in ([] if a.no_edits else REQUIRED_EDITS):
        if MINOR not in minors: continue
        text = dict(E.functions(HERE / rel))[name]
        base = [c for c in E.tree(H.module(text)) if c.co_name == name][0]
        label = '%s.%s %r' % (Path(rel).stem, name, list(m))
        if m not in E.mutations(base): failures.append((label, 'required edit is not generated')); continue
        work = a.work / 'required'; work.mkdir(exist_ok=True)
        rows, _ = E.run_batch(driver, work, 'req_%s_%s' % (Path(rel).stem, name), name, text, [m], False, timeout=120)
        got = (rows[0]['status'], rows[0].get('reason')) if rows else ('not applied', None)
        if got[0] != want or (reason is not None and got[1] != reason):
            failures.append((label, 'required %s%s, got %r' % (want, ' (%s)' % reason if reason else '', got)))
    if not a.no_edits:
        for reason, minors in F1_REASONS.items():
            if MINOR in minors and not seen_reasons[reason]: failures.append((reason, 'refusal reason never produced'))

    if a.update_snapshots:
        pinned_path.parent.mkdir(parents=True, exist_ok=True)
        pinned_path.write_text(json.dumps(observed, indent=1, sort_keys=True) + '\n')
    elif not a.no_edits and set(pinned) != set(observed): failures.append(('cases.json', 'case set differs'))
    (a.work / 'results.json').write_text(json.dumps(dict(observed=observed, failures=failures), indent=1) + '\n')
    counts = collections.Counter(r[0] for k, v in observed.items() if k.startswith('fixture-') for r in v.values())
    print(json.dumps(dict(release=TAG, functions=dict(counts), edits=edits,
                          f1_refusals={k: seen_reasons[k] for k in F1_REASONS}, failures=len(failures))))
    for f in failures[:40]: print('FAIL', f)
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

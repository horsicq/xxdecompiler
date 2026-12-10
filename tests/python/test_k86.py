# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K86 3.10-3.14: line-table, constant and exception-table edits that F1 accepted with a mismatch.

Compile and compare only: the fixtures under k86/sources are compiled, decompiled and compared,
never executed.

1. Fixtures. Every top-level function of k86/sources/*.py is verified (the printed source compiles to
   the identical code object) or refused; status and first refusal reason are pinned in
   k86/expected/<release>/cases.json and the printed modules in k86/expected/<release>/<fixture>.py
   (both regenerated with --update-snapshots). REQUIRED names functions that must verify.
2. One-fact edits (K76's generator; line, constant and exception-table classes) of every fixture function: every edited copy is refused or
   verified, never accepted with a mismatch; counts per status and per refusal reason are pinned.
3. One-fact rows (REQUIRED_EDITS): single edits of F1's inherited accepted-mismatch list. Each must be
   verified (the line-table rows: the structure decides the printed marker) or refused with the
   stated K86 reason (one row per reason and release).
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
import test_proof_gaps as H
import edits as E
from sweep_batches import compare_copy, run_isolated

FIXTURES = ['k86/sources/markers.py']
# Functions that must verify. The others are refused on some releases by older rules, as by F1's driver
# (drain: 3.10-3.13 finally/loop regions; pick: 3.11 dead-code and 3.14 loop shape; settle, classify: 3.14).
REQUIRED = ['two_exits', 'guarded_quit', 'first_match', 'run_ready', 'count_small']     + (['drain'] if MINOR >= 14 else []) + (['pick'] if MINOR in (10, 12, 13) else [])     + (['settle', 'classify'] if MINOR <= 13 else [])
# Edit classes judged here (jump edits are K85's lane: two 3.10/3.11 jump edits of count_small and run_ready
# are accepted with a mismatch by F1's driver too).
CLASSES = ('line', 'line_only', 'line_only_nops', 'nolines', 'const', 'exc_end', 'exc_start', 'exc_point',
           'exc_target', 'exc_depth', 'exc_lasti', 'exc_del', 'none')

MARKER = 'line marker before a finally copy is protected by the try it leaves'
COPY = '3.10/3.12 copy a short return block into every jump to it'
BEFORE = "a folded container's element constant precedes the container in the pool"
NO_OWNER = 'only call keyword names, map keys or an import list name a constant no instruction loads'
UNUSED = "3.12+ removes unused constants: a slot only a loaded container's element names is not compiler output"
# (seed, function, edit, minor, expected status, expected reason or None)
REQUIRED_EDITS = [
    ('f1/sources/finally_marker.py', 'nested_pass_after', ('nolines',), 10, 'verified', None),
    ('f1/sources/latch_shapes.py', 'match_case_c', ('const', 6, 2), 10, 'fallback',
     'retained scalar constant has no spelling inside a match pattern'),
    ('f1/sources/latch_try.py', 'if_arms_return', ('const', 9, 0), 10, 'fallback',
     'retained scalar spelling would move a literal return across protection'),
    ('f1/sources/finally_marker.py', 'call_continue_finally', ('line', 12, 'first'), 11, 'verified', None),
    ('f1/sources/finally_marker.py', 'nested_pass', ('const', 31, 1), 11, 'fallback',
     '3.11 copies only the implicit return None behind a finally copy'),
    ('f1/sources/fused_marker.py', 'return_arm', ('exc_end', 0, 1), 11, 'fallback', MARKER),
    ('f1/sources/latch_shapes.py', 'match_case_c', ('const', 7, 2), 11, 'fallback',
     'retained scalar constant has no spelling inside a match pattern'),
    ('f1/sources/latch_try.py', 'if_arms_return', ('const', 10, 0), 11, 'fallback',
     'retained scalar spelling would move a literal return across protection'),
    ('f1/sources/latch_try.py', 'if_arms_return', ('const', 16, 1), 11, 'fallback',
     '3.11 clones only the implicit return None as a loop exit'),
    ('f1/sources/fused_marker.py', 'return_arm', ('exc_end', 0, 1), 12, 'fallback', MARKER),
    ('f1/sources/fused_marker.py', 'return_arm', ('exc_end', 0, 1), 13, 'fallback', MARKER),
    ('f1/sources/latch_shapes.py', 'module_like', ('const', 16, 0), 14, 'fallback',
     '3.14 loads a small int with LOAD_SMALL_INT, never LOAD_CONST'),
    ('f1/sources/latch_try.py', 'comp_if', ('exc_point', 15, (106, 3, 0)), 14, 'fallback',
     "3.14 NOT_TAKEN marker of an unprotected branch has a handler that is not a try's"),
    ('binding_tail/src/shared_returns.py', 'shared_arm', ('const', 24, 1), 10, 'fallback', COPY),
    ('binding_tail/src/shared_returns.py', 'shared_arm', ('const', 23, 1), 12, 'fallback', COPY),
    ('remnants/src/literal_slots.py', 'choose', ('const', 23, 1), 10, 'fallback', BEFORE),
    ('remnants/src/literal_slots.py', 'choose', ('const', 28, 5), 11, 'fallback', BEFORE),
    ('fixtures/src/p3/call_variants.py', 'f', ('const', 50, 0), 10, 'fallback', NO_OWNER),
    ('fixtures/src/p3/call_variants.py', 'f', ('const', 58, 0), 11, 'fallback', NO_OWNER),
    ('remnants/src/literal_slots.py', 'choose', ('const', 26, 2), 12, 'fallback', UNUSED),
    ('remnants/src/literal_slots.py', 'choose', ('const', 25, 5), 13, 'fallback', UNUSED),
    ('fixtures/src/p3/call_variants.py', 'f', ('const', 59, 3), 14, 'fallback', UNUSED),
    ('f1/sources/latch_try.py', 'control_no_continue', ('jump', 8, 16), 11, 'fallback',
     "3.11 places a try's else suite before its handlers; no jump from outside the try enters it"),
    ('f1/sources/latch_try.py', 'match_plain', ('jump', 17, 3), 11, 'verified', None),
] + [('fixtures/src/cleanup/finally_return.py', 'run', ('exc_start', 0, -1), minor, 'fallback',
      "exception table protects the function's entry RESUME") for minor in (11, 12, 13, 14)] \
  + [('f1/sources/finally_marker.py', 'call_continue_finally', m, minor, 'verified', None)
     for minor in (11, 12, 13, 14) for m in (('line_only', 5), ('nolines',))] \
  + [('f1/sources/finally_marker.py', 'call_continue_finally', ('line', 11, 'first'), minor, 'verified', None)
     for minor in (12, 13, 14)]


def tree(code):
    yield code
    for k in code.co_consts:
        if type(k) is types.CodeType: yield from tree(k)


def main():
    p = argparse.ArgumentParser(); p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True); p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--no-edits', action='store_true', help='fixtures and required facts only')
    a = p.parse_args(); a.work.mkdir(parents=True, exist_ok=True)
    driver = a.driver.resolve()
    expected = HERE / 'k86/expected' / TAG
    pinned_path = expected / 'cases.json'
    pinned = {} if a.update_snapshots or not pinned_path.exists() else json.loads(pinned_path.read_text())
    observed, failures = {}, []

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
        try:
            candidate = compile(out.read_bytes(), '<k86>', 'exec', dont_inherit=True, optimize=0)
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
        for name in REQUIRED:
            if rows.get(name, [''])[0] != 'verified': failures.append((stem + '.' + name, 'required verified, got %r' % (rows.get(name),)))

    # 2. One-fact edits of every fixture function.
    edits = 0
    for rel in ([] if a.no_edits else FIXTURES):
        texts = dict(E.functions(HERE / rel)); stem = Path(rel).stem
        for name in sorted(texts):
            base = [c for c in E.tree(H.module(texts[name])) if c.co_name == name][0]
            muts = [m for m in [('none',)] + list(E.mutations(base)) if m[0] in CLASSES]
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
                        if status in ('fallback', 'failed'): reasons[r.get('reason') or ''] += 1
                        elif status != 'verified':
                            failures.append(('%s.%s %r' % (stem, name, r['m']), '%s: %s' % (status, r.get('reason'))))
            row = dict(statuses=dict(sorted(statuses.items())), reasons=dict(sorted(reasons.items())))
            observed['edits-%s-%s' % (stem, name)] = row
            if not a.update_snapshots and pinned.get('edits-%s-%s' % (stem, name)) != row:
                failures.append((stem + '.' + name, 'pinned edit statuses/reasons differ'))

    # 3. One-fact rows of F1's inherited list.
    required = 0
    for rel, name, m, minor, want, reason in ([] if a.no_edits else REQUIRED_EDITS):
        if MINOR != minor: continue
        required += 1
        text = dict(E.functions(HERE / rel))[name]
        base = [c for c in E.tree(H.module(text)) if c.co_name == name][0]
        label = '%s.%s %r' % (Path(rel).stem, name, list(m))
        if m not in E.mutations(base): failures.append((label, 'required edit is not generated')); continue
        work = a.work / 'required'; work.mkdir(exist_ok=True)
        rows, _ = E.run_batch(driver, work, 'req_%s_%s' % (Path(rel).stem, name), name, text, [m], False, timeout=120)
        got = (rows[0]['status'], rows[0].get('reason')) if rows else ('not applied', None)
        if got[0] != want or (reason is not None and got[1] != reason):
            failures.append((label, 'required %s%s, got %r' % (want, ' (%s)' % reason if reason else '', got)))

    if a.update_snapshots:
        pinned_path.parent.mkdir(parents=True, exist_ok=True)
        pinned_path.write_text(json.dumps(observed, indent=1, sort_keys=True) + '\n')
    elif not a.no_edits and set(pinned) != set(observed): failures.append(('cases.json', 'case set differs'))
    (a.work / 'results.json').write_text(json.dumps(dict(observed=observed, failures=failures), indent=1) + '\n')
    counts = collections.Counter(r[0] for k, v in observed.items() if k.startswith('fixture-') for r in v.values())
    print(json.dumps(dict(release=TAG, functions=dict(counts), edits=edits, required_rows=required, failures=len(failures))))
    for f in failures[:40]: print('FAIL', f)
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

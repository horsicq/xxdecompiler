# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K85 3.6-3.14: jumps aimed at a loop header or a loop latch (compile only).

The fixtures under k85/sources are compiled, decompiled and compared, never executed.

1. Fixtures. Every top-level function of k85/sources/loop_jumps.py (and, 3.10+,
   loop_match.py) is verified (the printed source compiles to the identical code
   object) or refused, never accepted with a mismatch. Status and first refusal
   reason are pinned in k85/expected/<release>/cases.json, the printed modules in
   k85/expected/<release>/<fixture>.py (both regenerated with --update-snapshots).
2. One-fact refusals (k85/targets.json): the jump edits F1 accepted with a mismatch
   (F1's inherited list, rows ["jump", from, to]), rebuilt with the generator that
   found them (K66's blockedit.py or K76's edits.py) and run alone. Each must end
   with its pinned status and reason: refused with a K85 reason, refused by an older
   check, or verified. The rows K85 leaves open are listed in OPEN and are only
   reported.
3. Jump and sense edits (K76's generator on 3.10-3.14, K66's on 3.6-3.9) of every
   fixture function: refused or verified, never accepted with a mismatch; the
   counts per status and refusal reason are pinned per function. Line, constant
   and exception-table edits belong to other lanes and are not run here.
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
sys.path.insert(0, str(HERE / 'k66'))
from sweep_batches import compare_copy, run_isolated
if MINOR >= 10:
    import edits as E76
    import test_proof_gaps as H
if MINOR <= 10:
    import blockedit as E66

FIXTURES = ['k85/sources/loop_jumps.py'] + (['k85/sources/loop_match.py'] if MINOR >= 10 else [])
EDIT_KINDS = ('jump', 'sense')
# Inherited rows K85 leaves open (accepted with a mismatch): (job, function, edit). See docs/PYTHON_K85.md.
OPEN = {('k66-39', 'try_in_finally_body', '["jump", 19, 27]'),
        # I15 (merged with K86): 3.11 control_no_continue [8, 16] / [8, 22] are refused by K86's else-zone
        # fact (C9) and match_plain [17, 3] verifies; they are pinned in k85/targets.json, no longer open.
        ('k76-312', 'with_mid', '["jump", 37, 3]'),
        ('k76-312', 'nested_while', '["jump", 14, 3]'),
        ('k76-313', 'nested_while', '["jump", 16, 3]'),
        # Reopened 2026-12-09 (rules M and R 3.10-3.12 withdrawn: they refused verified edits in the
        # full-fixture sweep fs-kS; the strict comparator does not compare a distant line identity).
        ('k76-311', 'while_and_c', '["jump", 13, 16]'),
        ('k76-311', 'while_try_n', '["jump", 17, 26]'),
        ('k76-312', 'while_and_c', '["jump", 12, 14]'),
        ('k76-311', 'try_in_if_else', '["jump", 26, 33]'),
        ('k76-311', 'try_then_more', '["jump", 26, 33]'),
        ('k76-312', 'if_else_first_c', '["jump", 14, 20]'),
        ('k76-312', 'with_mid', '["jump", 20, 26]'),
        ('k76-312', 'mid_continue', '["jump", 14, 20]'),
        ('k76-312', 'try_in_if_else', '["jump", 13, 19]'),
        ('k76-312', 'try_then_more', '["jump", 13, 19]'),
        ('k76-312', 'two_continues', '["jump", 14, 22]')}
# Jump edits of the K85 fixtures still accepted with a mismatch: (fixture stem, function, edit, releases).
# drain, try_quiet, dispatch, with_branch, inner_while and drain_else [14, 21] repeat the open inherited
# shapes (while_try_n, control_no_continue, match_plain, with_mid, nested_while, while_else_c);
# dispatch_skip and dispatch_guard are a case exit that leaves past the statement after its match (the
# exit jump has no owner in the recovered tree); guarded_nested (3.12/3.13) and drain_else [1, 14]
# (3.8/3.9, K66 generator) are new shapes; guarded [4, 8] (3.13) is two_jumps (rule F stops at 3.12).
# All open, see docs/PYTHON_K85.md.
OPEN_EDITS = {('loop_jumps', 'drain', ('jump', 17, 26), range(11, 12)),
              ('loop_jumps', 'try_quiet', ('jump', 8, 16), range(11, 12)),
              ('loop_jumps', 'try_quiet', ('jump', 8, 22), range(11, 12)),
              ('loop_match', 'dispatch', ('jump', 17, 3), range(11, 12)),
              ('loop_match', 'dispatch_skip', ('jump', 17, 33), range(11, 12)),
              ('loop_match', 'dispatch_skip', ('jump', 20, 33), range(11, 12)),
              ('loop_match', 'dispatch_guard', ('jump', 19, 30), range(11, 12)),
              ('loop_match', 'dispatch_guard', ('jump', 19, 36), range(11, 12)),
              ('loop_match', 'dispatch_skip', ('jump', 17, 26), range(10, 11)),
              ('loop_match', 'dispatch_guard', ('jump', 16, 25), range(10, 11)),
              ('loop_match', 'dispatch_guard', ('jump', 16, 29), range(10, 11)),
              ('loop_jumps', 'guarded_nested', ('jump', 3, 6), range(12, 13)),
              ('loop_jumps', 'guarded_nested', ('jump', 3, 13), range(12, 13)),
              ('loop_jumps', 'with_branch', ('jump', 37, 3), range(12, 13)),
              ('loop_jumps', 'inner_while', ('jump', 14, 3), range(12, 13)),
              ('loop_match', 'dispatch_guard', ('jump', 18, 28), range(12, 13)),
              ('loop_jumps', 'guarded_nested', ('jump', 4, 8), range(13, 14)),
              ('loop_jumps', 'guarded_nested', ('jump', 4, 15), range(13, 14)),
              ('loop_jumps', 'inner_while', ('jump', 16, 3), range(13, 14)),
              ('loop_match', 'dispatch_guard', ('jump', 19, 29), range(13, 14)),
              ('loop_jumps', 'guarded', ('jump', 4, 8), range(13, 14)),
              ('loop_jumps', 'drain_else', ('jump', 14, 21), range(14, 15)),
              ('loop_jumps', 'drain_else', ('jump', 1, 14), range(8, 10)),
              # Reopened 2026-12-09 with the inherited rows they repeat (rules M and R 3.10-3.12 withdrawn).
              ('loop_jumps', 'drain_skip', ('jump', 13, 16), range(11, 12)),
              ('loop_jumps', 'try_skip', ('jump', 26, 33), range(11, 12)),
              ('loop_jumps', 'try_skip_else', ('jump', 26, 33), range(11, 12)),
              ('loop_jumps', 'keep_nested', ('jump', 14, 20), range(12, 13)),
              ('loop_jumps', 'keep_two_continues', ('jump', 14, 22), range(12, 13)),
              ('loop_jumps', 'drain_skip', ('jump', 12, 14), range(12, 13)),
              ('loop_jumps', 'try_skip', ('jump', 13, 19), range(12, 13)),
              ('loop_jumps', 'try_skip_else', ('jump', 13, 19), range(12, 13)),
              ('loop_jumps', 'with_branch', ('jump', 20, 26), range(12, 13))}
# Every K85 refusal reason and the releases whose targets must produce it.
K85_REASONS = {
    'legacy jump to an unconditional jump is witnessed only by a printed continue (a continue never names the jump it was threaded through)': range(6, 10),
    '3.10/3.11 conditional jump aims at a for loop header (the compiler aims it at the latch or a continue)': range(10, 12),
    'unconditional jump to the next instruction (the compiler removes it)': range(10, 14),
    # I15: the only 3.11 rule-B target (k76-311 with_only_continue) is refused first by K86's else-zone fact (C9).
    '3.10/3.11 backward jump aims at another jump (the compiler aims every backward jump at a loop header)': range(10, 11),
    'forward jump skips one backward jump to reach an equal one behind it': range(10, 12),
    "3.10/3.11 with statement's normal exit skips the code its cleanup handler falls into": range(10, 12),
    'with body ends in a printed continue but its normal exit does not jump to the loop header': range(11, 12),
    'two exits of one try statement reach the same code through different jumps (the compiler aims both at the statement after it)': range(11, 12),
    "a finally statement's entry marker carries a line its jumps do not give it (a statement without code is missing)": range(11, 15),
    "the only jump into a finally statement's normal copy leaves no line marker (the compiler gives that entry the jump's line)": range(11, 14),
    'unconditional jump aims at a bare return None block the compiler copies into it': (),
    '3.12+ forward jump aims at a small return block (the compiler copies that block into the jump)': (12, 13, 14),
    "a jump from inside an if statement's body aims at its else part (the compiler jumps over the else part)": (10, 11, 12, 13, 14),
    "3.12+ jump aims at a for loop's END_FOR (only the loop's FOR_ITER goes there)": (12, 13, 14),
    "3.10/3.11 backward jump to a while statement's entry test without a printed continue (the loop's own latch repeats the test at its end)": range(11, 12),
}


def tree(code):
    yield code
    for k in code.co_consts:
        if type(k) is types.CodeType: yield from tree(k)


def functions(path):
    return E76.functions(path) if MINOR >= 10 else E66.functions(path)


def base_code(text, name):
    if MINOR >= 10: return [c for c in E76.tree(H.module(text)) if c.co_name == name][0]
    return [c for c in E66.tree(E66.module(text, '<s>')) if c.co_name == name][0]


def run_edits(driver, work, stem, name, text, muts, generator):
    if generator == 'k66': return E66.run_batch(driver, work, stem, name, text, muts, timeout=120)
    return E76.run_batch(driver, work, stem, name, text, muts, False, timeout=120)


def main():
    p = argparse.ArgumentParser(); p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True); p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--no-edits', action='store_true', help='fixtures and one-fact refusals only')
    a = p.parse_args(); a.work.mkdir(parents=True, exist_ok=True)
    driver = a.driver.resolve()
    expected = HERE / 'k85/expected' / TAG
    pinned_path = expected / 'cases.json'
    pinned = {} if a.update_snapshots or not pinned_path.exists() else json.loads(pinned_path.read_text())
    observed, failures = {}, []

    # 1. Fixtures: per top-level function, verified or refused.
    for rel in FIXTURES:
        source = HERE / rel; stem = source.stem
        code = compile(source.read_bytes(), source.name, 'exec', dont_inherit=True, optimize=0)
        pyc, out = a.work / (stem + '.pyc'), a.work / (stem + '.out.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12 if MINOR >= 7 else 8) + marshal.dumps(code))
        if out.exists(): out.unlink()
        proc = subprocess.run([str(driver), str(pyc), str(out)], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              timeout=300, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        if proc.returncode not in (0, 2):
            failures.append((stem, 'driver rc %d' % proc.returncode)); continue
        unit = json.loads(proc.stdout.decode('utf-8'))
        labels = list(tree(code))
        assert len(labels) == len(unit['code_objects']), (stem, len(labels), len(unit['code_objects']))
        try:
            candidate = compile(out.read_bytes(), '<k85>', 'exec', dont_inherit=True, optimize=0)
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

    # 2. One-fact refusals of F1's inherited jump rows.
    targets = json.loads((HERE / 'k85/targets.json').read_text())
    seen = collections.Counter(); open_rows = []
    work = a.work / 'targets'; work.mkdir(exist_ok=True)
    for job, seed, name, m, want, reason in targets:
        gen, release = job.split('-')
        if release != '3%d' % MINOR: continue
        if (job, name, m) in OPEN:
            open_rows.append((job, name, m)); continue
        text = dict((E66 if gen == 'k66' else E76).functions(HERE / seed))[name]
        stem = 'tgt_%s_%s_%d' % (Path(seed).stem, name, len(seen) + len(open_rows))
        rows, _ = run_edits(driver, work, stem, name, text, [tuple(json.loads(m))], gen)
        got = (rows[0]['status'], rows[0].get('reason')) if rows else ('not applied', None)
        seen[got[1] or ''] += 1
        if got != (want, reason): failures.append(('%s %s %s' % (job, name, m), 'expected %r, got %r' % ((want, reason), got)))
    for r, minors in K85_REASONS.items():
        if MINOR in minors and not seen[r]: failures.append((r, 'K85 refusal reason never produced by the targets'))

    # 3. Jump and sense edits of every fixture function.
    edits = 0; open_hits = []
    for rel in ([] if a.no_edits else FIXTURES):
        stem = Path(rel).stem
        for name, text in functions(HERE / rel):
            base = base_code(text, name)
            muts = [m for m in (E76.mutations(base) if MINOR >= 10 else E66.mutations(base)) if m[0] in EDIT_KINDS]
            statuses, reasons = collections.Counter(), collections.Counter()
            ework = a.work / 'edits'; ework.mkdir(exist_ok=True)

            def batch(batch_stem, batch_name, batch_text, piece):
                return run_edits(driver, ework, batch_stem, batch_name, batch_text, piece, 'k76' if MINOR >= 10 else 'k66')
            for at in range(0, len(muts), 150):
                for rows, module_status in run_isolated(batch, '%s_%s_%d' % (stem, name, at), name, text, muts[at:at + 150]):
                    for r in rows:
                        status = r['status']; edits += 1
                        if module_status == 'does_not_compile' and status == 'verified': status = 'does_not_compile'
                        statuses[status] += 1
                        if status in ('fallback', 'failed'): reasons[r.get('reason') or ''] += 1
                        elif status != 'verified':
                            if any(o[:3] == (stem, name, tuple(r['m'])) and MINOR in o[3] for o in OPEN_EDITS):
                                open_hits.append([stem, name, r['m'], status])
                            else:
                                failures.append(('%s.%s %r' % (stem, name, r['m']), '%s: %s' % (status, r.get('reason'))))
            row = dict(statuses=dict(sorted(statuses.items())), reasons=dict(sorted(reasons.items())))
            observed['edits-%s-%s' % (stem, name)] = row
            if not a.update_snapshots and pinned.get('edits-%s-%s' % (stem, name)) != row:
                failures.append((stem + '.' + name, 'pinned edit statuses/reasons differ'))

    if a.update_snapshots:
        pinned_path.parent.mkdir(parents=True, exist_ok=True)
        pinned_path.write_text(json.dumps(observed, indent=1, sort_keys=True) + '\n')
    elif not a.no_edits and set(pinned) != set(observed): failures.append(('cases.json', 'case set differs'))
    (a.work / 'results.json').write_text(json.dumps(dict(observed=observed, failures=failures, open=open_rows, open_edits=open_hits), indent=1) + '\n')
    counts = collections.Counter(r[0] for k, v in observed.items() if k.startswith('fixture-') for r in v.values())
    print(json.dumps(dict(release=TAG, functions=dict(counts), targets=sum(seen.values()), open=len(open_rows), edits=edits, open_edits=len(open_hits),
                          k85_refusals={k: seen[k] for k in K85_REASONS if MINOR in K85_REASONS[k]}, failures=len(failures))))
    for f in failures[:40]: print('FAIL', f)
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

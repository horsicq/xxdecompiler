# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K80 round 2: protected tails without loops, snapshots and one-fact refusals.

Compile only. The original source, its mutations and the decompiler output are never run.

Proofs exercised (src/xxdecompiler_python_k80.c):
  else_tail      an else suite ending in a nested try passes that try's shared terminal suffix to
                 the outer try (else_nested_try, guarded_release);
  branch_deferred an if statement forwards an arm's deferred suffix, or claims it as a cloned exit of
                 its identical terminal continuation (handler_then_branch, guarded_release);
  with_return    a bare return inside a with suite (locked_bare_return);
  crossed_exit   a 3.10/3.11 decision's later false-edge copy of the terminal exit (guarded_insert).
"""
import argparse, collections, importlib.util, json, marshal, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'k76'))
import compare_code as oracle
import test_proof_gaps as H
import edits as E
MINOR = sys.version_info[1]
NAMES = ('else_nested_try', 'handler_then_branch', 'guarded_release', 'locked_bare_return', 'guarded_insert')
# Functions this release must recover (the others keep their documented refusals).
EXPECTED = {10: NAMES[:4], 11: NAMES, 12: NAMES, 13: NAMES, 14: NAMES[:3] + NAMES[4:]}


# Accepted mismatches that the I11b driver already had (same edit, same output); reported, not K80's.
# A with suite's final normal return of a non-None constant without the return line marker, and
# (3.14) a docstring constant returned by a copied implicit-return block of a decision.
KNOWN_INHERITED = {(10, 'locked_bare_return', ('const', 32, 0)), (12, 'locked_bare_return', ('const', 29, 0)),
                   (13, 'locked_bare_return', ('const', 29, 0)), (14, 'locked_bare_return', ('const', 36, 0)),
                   (14, 'guarded_insert', ('const', 26, 0)), (14, 'guarded_insert', ('const', 28, 0)),
                   (14, 'guarded_insert', ('const', 30, 0))}


def required(name, base):
    """One-fact edits the recovered shape must refuse: the exception protocol facts (handler depth,
    lasti) of every table entry. A changed copied return constant is a different, possibly valid,
    source and is covered by the exhaustive sweep (verified or refused, never a mismatch)."""
    muts = []
    if MINOR >= 11:
        for k in range(len(H.table_parse(base.co_exceptiontable))):
            muts += [('exc_depth', k, 1), ('exc_lasti', k)]
    # Proof-specific facts: the compared copy must stay identical to its original.
    rows = H.decode(base)
    text = next((k for k, v in enumerate(base.co_consts) if isinstance(v, str)), None)
    tests = [i for i, r in enumerate(rows) if r['name'].startswith('POP_JUMP')]
    dispatch = next(i for i, r in enumerate(rows) if r['name'] in ('PUSH_EXC_INFO', 'SETUP_FINALLY', 'SETUP_WITH'))         if MINOR >= 11 else len(rows)
    if text is None:
        return muts
    if name == 'handler_then_branch' and MINOR in (12, 13):
        # branch_deferred: the false edge's continuation copy, the clone source of the arm's suffix.
        muts.append(('const', rows[[t for t in tests if t < dispatch][-1]]['target'], text))
    if name == 'guarded_insert' and MINOR == 11:
        # crossed_exit: each test's own copy of the implicit return.
        muts += [('const', rows[t]['target'], text) for t in tests[:2]]
    if name == 'locked_bare_return' and MINOR in (11, 12, 13):
        # with_return: the first argument of the manager's exit call behind the return marker.
        marker = next(i for i, r in enumerate(rows) if r['name'] == 'NOP' and i > tests[0])
        muts.append(('const', marker + 1, text))
    return muts


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    work = a.work / tag
    work.mkdir(parents=True, exist_ok=True)
    seed = HERE / 'k80/sources/round2.py'
    code = compile(seed.read_bytes(), 'k80/round2.py', 'exec', dont_inherit=True)
    pyc, source = work / 'round2.pyc', work / 'round2.py'
    if MINOR >= 14:
        from test_k68 import preserved_payload
        pyc.write_bytes(preserved_payload(code, code))
    else:
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code))
    proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(source)], capture_output=True,
                          timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    assert proc.returncode in (0, 2), proc.stderr
    unit = json.loads(proc.stdout)
    result = oracle.compare_paths(pyc, source, unit=unit)
    assert result['status'] in ('verified', 'incomplete'), result
    assert unit['structured'] == sum(r['status'] == 'verified' for r in result['code_objects']), result
    by_name = {r['qualified_name']: r for r in unit['code_objects']}
    expected = EXPECTED.get(MINOR, ())
    assert all(by_name[n]['outcome'] == 'structured' for n in expected), unit
    snapshot = HERE / 'k80/expected' / tag / 'round2.py'
    if a.update_snapshots:
        snapshot.parent.mkdir(parents=True, exist_ok=True)
        snapshot.write_bytes(source.read_bytes())
    assert source.read_bytes() == snapshot.read_bytes(), ('snapshot', tag)
    texts = dict(E.functions(seed))
    failures, checked, counts, refusals = [], 0, collections.Counter(), []
    for name in expected:
        base = next(c for c in E.tree(H.module(texts[name])) if c.co_name == name)
        for number, mutation in enumerate(required(name, base)):
            # Isolated: a malformed sibling table could otherwise mask this witness.
            got, status = E.run_batch(a.driver.resolve(), work, 'refuse_%s_%d' % (name, number),
                                      name, texts[name], [mutation], False)
            assert status != 'does_not_compile', status
            # I12: a required witness must produce exactly one judged copy; never skip it.
            assert len(got) == 1, (name, number, mutation, status, got)
            checked += 1
            refusals.append(dict(function=name, **got[0]))
            if got[0]['status'] not in ('fallback', 'failed'):
                failures.append((name, 'required refusal', got[0]))
    if MINOR == 10:
        # The inherited round-1 hole: the first test's taken edge retargeted into the true arm's
        # manager exit copy (one copy, two entering edges) must be refused.
        ctexts = dict(E.functions(HERE / 'k80/sources/conditions.py'))
        got, status = E.run_batch(a.driver.resolve(), work, 'refuse_shared_exit', 'manager_branch',
                                  ctexts['manager_branch'], [('jump', 4, 24)], False)
        assert status != 'does_not_compile' and len(got) == 1, (status, got)
        checked += 1
        refusals.append(dict(function='manager_branch', **got[0]))
        if got[0]['status'] not in ('fallback', 'failed'):
            failures.append(('manager_branch', 'required shared exit refusal', got[0]))
    for name in NAMES:
        base = next(c for c in E.tree(H.module(texts[name])) if c.co_name == name)
        muts = [('none',)] + E.mutations(base)
        for at in range(0, len(muts), 150):
            rows, status = E.run_batch(a.driver.resolve(), work, '%s_%d' % (name, at), name,
                                       texts[name], muts[at:at + 150], False)
            assert status != 'does_not_compile', (name, status)
            for row in rows:
                checked += 1
                counts[row['status']] += 1
                if row['status'] in ('MISMATCH', 'driver_failed') and (MINOR, name, tuple(row['m'])) not in KNOWN_INHERITED:
                    failures.append((name, row))
    record = dict(release=tag, checked=checked, counts=dict(counts), required_refusals=refusals, failures=failures)
    (work / 'summary.json').write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps(dict(release=tag, checked=checked, counts=dict(counts), required=len(refusals),
                          failures=len(failures))))
    assert not failures, failures


if __name__ == '__main__':
    main()

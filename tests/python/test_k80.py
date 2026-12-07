# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K80 protected continuations, snapshots and original single-fact refusals.

Compile only. The original source, mutations and decompiler output are never run.
"""
import argparse, collections, importlib.util, json, marshal, opcode, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'k76'))
import compare_code as oracle
import test_proof_gaps as H
import edits as E
MINOR = sys.version_info[1]
NAMES = ('protected_return', 'sequential_bare', 'sequential_typed',
         'call_after_comprehension', 'tuple_after_comprehension',
         'protected_identity', 'protected_none', 'protected_ordered', 'protected_checked')
_apply = E.apply


def apply(code, mutation):
    if mutation[0] == 'raw_op':
        raw = bytearray(code.co_code)
        row = H.decode(code)[mutation[1]]
        raw[E.op_at(row)] = opcode.opmap[mutation[2]]
        return code.replace(co_code=bytes(raw))
    if mutation[0] == 'raw_arg':
        raw = bytearray(code.co_code)
        row = H.decode(code)[mutation[1]]
        raw[E.op_at(row) + 1] = mutation[2]
        return code.replace(co_code=bytes(raw))
    if mutation[0] == 'nested_flag':
        return code.replace(co_flags=code.co_flags ^ 16)
    return _apply(code, mutation)


E.apply = apply


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    tag = 'py%d%d' % sys.version_info[:2]
    work = a.work / tag
    work.mkdir(parents=True, exist_ok=True)
    seed = HERE / 'k80/sources/conditions.py'
    code = compile(seed.read_bytes(), 'k80/conditions.py', 'exec', dont_inherit=True)
    pyc, source = work / 'conditions.pyc', work / 'conditions.py'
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
    if MINOR in (12, 13):
        assert all(by_name[n]['outcome'] == 'structured' for n in NAMES), unit
    snapshot = HERE / 'k80/expected' / tag / 'conditions.py'
    if a.update_snapshots:
        snapshot.parent.mkdir(parents=True, exist_ok=True)
        snapshot.write_bytes(source.read_bytes())
    assert source.read_bytes() == snapshot.read_bytes(), ('snapshot', tag)
    texts = dict(E.functions(seed))
    failures, checked, counts, refusals = [], 0, collections.Counter(), []
    # Explicit, hand-built one-fact controls for the new proof boundaries.
    if MINOR in (12, 13):
        for name in ('protected_return', 'sequential_bare', 'call_after_comprehension'):
            base = next(c for c in E.tree(H.module(texts[name])) if c.co_name == name)
            rows = H.decode(base)
            muts = []
            if name == 'sequential_bare':
                marker = [i for i, r in enumerate(rows) if r['name'] == 'NOP'][1]
                muts += [('nolines',), ('line', marker, 'none'), ('line', marker, 'first'), ('raw_arg', marker, 1)]
            else:
                test = next(i for i, r in enumerate(rows) if 'POP_JUMP' in r['name'])
                target = next(i for i, r in enumerate(rows) if i > test and r['name'] == 'CALL')
                muts += [('jump', test, target)]
            muts += [('exc_depth', 0, 1), ('exc_lasti', 0)]
            muts += [('nested_flag',)]
            for number, mutation in enumerate(muts):
                # Header inconsistencies can refuse sibling functions too.
                # Isolate witnesses so another edit cannot mask this one.
                got, status = E.run_batch(a.driver.resolve(), work, 'refuse_%s_%d' % (name, number),
                                         name, texts[name], [mutation], False)
                assert status != 'does_not_compile', status
                assert len(got) == 1, (name, mutation, got)
                for row in got:
                    checked += 1
                    refusals.append(dict(function=name, **row))
                    if row['status'] not in ('fallback', 'failed'):
                        failures.append((name, 'required refusal', row))
    if MINOR == 14:
        name = 'call_after_comprehension'
        base = next(c for c in E.tree(H.module(texts[name])) if c.co_name == name)
        producer = next(i for i, row in enumerate(H.decode(base)) if row['name'] == 'TO_BOOL')
        rows, status = E.run_batch(a.driver.resolve(), work, 'refuse_boolean_producer', name,
                                   texts[name], [('raw_op', producer, 'NOP')], False)
        assert status != 'does_not_compile' and len(rows) == 1, (status, rows)
        checked += 1
        refusals.append(dict(function=name, **rows[0]))
        if rows[0]['status'] not in ('fallback', 'failed'):
            failures.append((name, 'required Boolean producer refusal', rows[0]))
    if MINOR in (12, 13):
        name = 'protected_return'
        base = next(c for c in E.tree(H.module(texts[name])) if c.co_name == name)
        load = next(i for i, row in enumerate(H.decode(base)) if row['name'] == 'LOAD_FAST' and row['arg'] == 0)
        rows, status = E.run_batch(a.driver.resolve(), work, 'refuse_checked_argument', name, texts[name],
                                   [('raw_op', load, 'LOAD_FAST_CHECK')], False)
        assert status != 'does_not_compile' and len(rows) == 1, (status, rows)
        checked += 1
        refusals.append(dict(function=name, **rows[0]))
        if rows[0]['status'] not in ('fallback', 'failed'):
            failures.append((name, 'required checked argument refusal', rows[0]))
    if MINOR in (13, 14):
        name = 'protected_ordered'
        base = next(c for c in E.tree(H.module(texts[name])) if c.co_name == name)
        compare = next((i, row) for i, row in enumerate(H.decode(base)) if row['name'] == 'COMPARE_OP')
        assert compare[1]['arg'] & 16, compare
        rows, status = E.run_batch(a.driver.resolve(), work, 'refuse_comparison_flag', name, texts[name],
                                   [('raw_arg', compare[0], compare[1]['arg'] ^ 16)], False)
        assert status != 'does_not_compile' and len(rows) == 1, (status, rows)
        checked += 1
        refusals.append(dict(function=name, **rows[0]))
        if rows[0]['status'] not in ('fallback', 'failed'):
            failures.append((name, 'required comparison flag refusal', rows[0]))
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
                if row['status'] in ('MISMATCH', 'driver_failed'):
                    failures.append((name, row))
    record = dict(release=tag, checked=checked, counts=dict(counts), required_refusals=refusals, failures=failures)
    (work / 'summary.json').write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps(record))
    assert not failures, failures


if __name__ == '__main__':
    main()

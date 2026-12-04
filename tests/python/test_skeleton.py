# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only branch/loop skeleton fixtures and adversarial edge mutations."""
import argparse
import collections
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_proof_gaps import decode, recode, rebuild
from test_branches import write


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    counts = collections.Counter()
    rows = []

    def check(name, code, refused=False, snapshot=None, complete=False):
        pyc = args.work/(name+'.pyc')
        output = args.work/(name+'.py')
        write(pyc, code)
        proc = subprocess.run([str(args.driver.resolve()), str(pyc), str(output)],
                              capture_output=True, timeout=30,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        assert not unit['failed'], (name, unit)
        result = oracle.compare_paths(pyc, output, unit=unit)
        assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
        assert unit['structured'] == sum(r['status']=='verified' for r in result['code_objects']), (name, unit, result)
        assert all(o['reason'] for o in unit['code_objects'] if o['outcome']=='fallback'), (name, unit)
        if refused:
            assert unit['code_objects'][1]['outcome']=='fallback', (name, unit)
            counts['counterexamples'] += 1
        elif snapshot or complete:
            assert unit['complete'] and result['status']=='verified', (name, unit, result)
            if snapshot:
                assert output.read_bytes()==snapshot.read_bytes(), ('snapshot differs', name, tag)
            counts['fixtures' if snapshot else 'controls'] += 1
        counts['verified_objects'] += unit['structured']
        rows.append(dict(name=name, unit=unit, comparison=result))

    seeds = {}
    for path in sorted((HERE/'skeleton/src').glob('*.py')):
        code = compile(path.read_bytes(), 'skeleton/'+path.name, 'exec', dont_inherit=True, optimize=0)
        seeds[path.stem] = code
        check(path.stem, code, snapshot=HERE/'skeleton/expected'/tag/path.name)

    # Re-encoding a 3.13 jump can change its cache width. Mutations use valid
    # location-free tables; these controls prove that this metadata change
    # alone does not cause the expected refusal.
    for name in ('call_continue', 'join_while', 'member_nested', 'infinite_effect'):
        control = rebuild(seeds[name], 'f', lambda code: recode(code, decode(code)))
        check(name+'_no_locations', control, complete=True)

    # Change a cloned callable to a different valid local. The stack remains
    # balanced, but a continue must not become a test of another callable.
    def clone_local(code):
        rows = decode(code)
        loads = [i for i,r in enumerate(rows) if r['name']=='LOAD_FAST' and r['arg']==0]
        rows[loads[-1]]['arg'] = 1
        return recode(code, rows)
    check('changed_condition_clone', rebuild(seeds['call_continue'], 'f', clone_local), refused=True)

    if sys.version_info[:2] >= (3, 11):
        # A plain source loop cannot spell an uninterruptible backedge. Each
        # recovery keeps I2fix's raw-opcode guard, including the skipped edge.
        def uninterruptible(code):
            rows = decode(code)
            back = next(i for i,r in enumerate(rows) if r['name']=='JUMP_BACKWARD')
            rows[back]['name'] = 'JUMP_BACKWARD_NO_INTERRUPT'
            return recode(code, rows)
        for name in ('join_while', 'member_nested', 'infinite_effect'):
            child = seeds[name].co_consts[0]
            if not any(r['name']=='JUMP_BACKWARD' for r in decode(child)):
                counts['mutation_not_applicable'] += 1
                continue
            check(name+'_no_interrupt', rebuild(seeds[name], 'f', uninterruptible), refused=True)

    # A skipped backedge cannot be replaced with a forward hop to the shared
    # latch, even though its stack depth and eventual destination are equal.
    def threaded_skip(code):
        rows = decode(code)
        backedges = [i for i,r in enumerate(rows) if r['name'] in ('JUMP_BACKWARD','JUMP_ABSOLUTE')
                     and r['target'] is not None and r['target'] < i]
        if len(backedges) < 2:
            return None
        first, latch = backedges[0], backedges[-1]
        rows[first]['name'] = 'JUMP_FORWARD'
        rows[first]['target'] = latch
        return recode(code, rows)
    threaded = threaded_skip(seeds['member_nested'].co_consts[0])
    if threaded is not None:
        changed = rebuild(seeds['member_nested'], 'f', lambda code: threaded)
        check('positive_threaded_skip', changed, refused=True)

    # A shortened inner arm must retain its false continue before the outer
    # elif; the positive-tail proof must decline it, even with real bytecode.
    short = compile('''def f(values, candidates, choose, decide):
    for value in values:
        if choose(value):
            if value not in candidates:
                return 11
        elif decide(value):
            return 17
    return 23
''', '<short-positive-arm>', 'exec', dont_inherit=True)
    check('short_positive_arm', short, refused=sys.version_info[:2]==(3, 12))

    # Duplicate None exits across a loop cannot be treated as an ordinary arm
    # join: omitting its else or making falloff explicit changes the compiler
    # history. These remain outside the new graph proof.
    none_tail = compile('''def f(flag, value, emit):
    if flag:
        while value:
            emit(value)
            value = emit(value)
    else:
        emit(flag)
''', '<copied-none-exits>', 'exec', dont_inherit=True)
    check('copied_none_exits', none_tail)

    report = dict(interpreter=oracle.fingerprint(), counts=dict(counts), rows=rows)
    (args.work/'report.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print(tag, json.dumps(dict(counts), sort_keys=True))


if __name__ == '__main__':
    main()

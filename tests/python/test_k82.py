# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K82 legacy (3.6-3.9) loop shapes: fixtures, snapshots and one-fact refusals.
Compile/compare only; nothing here executes a decompiled or compiled body."""
import argparse, json, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support

# Fixtures that every object of must verify, per release.
COMPLETE = {
    'empty_arm': ('py36', 'py37', 'py38', 'py39'),
    'break_join': ('py36', 'py37', 'py38', 'py39'),
    'threaded_loop': ('py36', 'py37', 'py38'),
    'threaded_try': ('py36', 'py37'),
    'folded_tests': ('py36', 'py37', 'py38', 'py39'),
    'unoptimized': ('py36', 'py37', 'py38', 'py39'),
}
# Refusal reasons of K82's own rules (pinned where the K82 check decides).
WHILE = 'legacy while test from bytecode would be constant-folded by the compiler'
TUPLE = 'legacy tuple of literals from bytecode would be constant-folded by the compiler'


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    legacy = sys.version_info < (3, 8)
    records = []
    baseline = {}

    def check(label, code, refuse=None, complete=False, reason=None, child=None, source=None):
        pyc = a.work / (label + '.pyc')
        output = a.work / (label + '.py')
        support.write_pyc(pyc, code)
        unit = support.run(a.driver, pyc, output)
        verdict = support.verdict(code, unit, output)
        row = dict(case=label, unit=unit, comparison=verdict)
        records.append(row)
        (a.work / 'results.json').write_text(json.dumps(records, indent=2) + '\n')
        # Every edit either refuses or verifies; nothing is accepted wrongly.
        assert verdict['status'] in ('verified', 'incomplete'), row
        assert unit['structured'] == sum(o['status'] == 'verified' for o in verdict['code_objects']), row
        if complete:
            assert unit['complete'] and verdict['status'] == 'verified', row
        if refuse:
            refused = support.entry(unit, refuse)
            assert refused['outcome'] in ('fallback', 'failed'), row
            if reason:
                assert reason in refused['reason'], row
        if child:
            # A child edit leaves the module and the untouched siblings as
            # the fixture had them.
            assert support.entry(unit, '<module>')['outcome'] == 'structured', row
            for o in verdict['code_objects']:
                if '-> ' + child not in o['path']:
                    assert o['status'] == baseline[source].get(o['path']), (o, row)
        return output, verdict

    roots = {}
    for source in sorted((HERE / 'k82/sources').glob('*.py')):
        code = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
        roots[source.stem] = code
        output, verdict = check('fixture-' + source.stem, code, complete=tag in COMPLETE[source.stem])
        baseline[source.stem] = {o['path']: o['status'] for o in verdict['code_objects']}
        snapshot = HERE / 'k82/expected' / tag / source.name
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        assert snapshot.read_bytes() == output.read_bytes(), str(snapshot)

    def edit(label, source, name, change, refuse=True, reason=None):
        root = roots[source]
        body = root if name == '<module>' else support.child(root, name)
        ops = support.decode(body)
        fields = change(ops, body)
        if fields is None:
            fields = dict(co_code=support.assemble(ops))
        body = support.changed(body, **fields)
        check(label, body if name == '<module>' else support.with_child(root, name, body),
              refuse=name if refuse else None, reason=reason, child=None if name == '<module>' else name,
              source=source)

    def nth(ops, name, n=0):
        return [i for i, r in enumerate(ops) if r[0] == name][n]

    def target(name, n, delta):
        def mutate(ops, body):
            ops[nth(ops, name, n)][2] += delta
        return mutate

    def rename(name, n, new):
        def mutate(ops, body):
            ops[nth(ops, name, n)][0] = new
        return mutate

    def aim(name, n, at_name, at_n):
        def mutate(ops, body):
            ops[nth(ops, name, n)][2] = nth(ops, at_name, at_n)
        return mutate

    def latch(ops):
        return [i for i, r in enumerate(ops) if r[0] == 'JUMP_ABSOLUTE' and r[2] is not None and r[2] < i][-1]

    # py_k82_empty_arm_loop: the empty suite's forward jump lands on the join,
    # the join lies before the plain latch, and only for iterators are below.
    edit('empty-join', 'empty_arm', 'skip_marked', target('JUMP_FORWARD', 0, 1))
    edit('empty-latch', 'empty_arm', 'skip_marked', target('JUMP_ABSOLUTE', -1, 1))
    # Stack-neutral: the empty suite's jump aimed at the latch itself (a
    # compiler threads that to the header, so the spelling is not a pass).
    edit('empty-join-latch', 'empty_arm', 'skip_marked',
         lambda ops, b: ops[nth(ops, 'JUMP_FORWARD')].__setitem__(2, nth(ops, 'JUMP_ABSOLUTE', -1)))
    edit('empty-stack', 'empty_arm', 'skip_marked', lambda ops, b: dict(co_stacksize=b.co_stacksize + 1))
    edit('empty-elif-join', 'empty_arm', 'drain', target('JUMP_FORWARD', 0, 1))
    edit('empty-nested-join', 'empty_arm', 'nested', target('JUMP_FORWARD', 0, 1))
    # py_k82_break_join: the break is that release's spelling aimed at the
    # loop exit, and the other arm reaches the join.
    brk = 'BREAK_LOOP' if legacy else 'JUMP_ABSOLUTE'
    edit('break-join', 'break_join', 'first_bad', target('JUMP_FORWARD', 0, 1))
    edit('break-stack', 'break_join', 'scan', lambda ops, b: dict(co_stacksize=b.co_stacksize + 1))
    if legacy:
        edit('break-spelling', 'break_join', 'scan', rename('BREAK_LOOP', 0, 'NOP'))
        edit('break-loop-exit', 'break_join', 'scan', target('SETUP_LOOP', 0, -1))
    else:
        edit('break-target', 'break_join', 'first_bad',
             lambda ops, b: ops[[i for i, r in enumerate(ops) if r[0] == brk and r[2] > i][0]].__setitem__(2,
                 ops[[i for i, r in enumerate(ops) if r[0] == brk and r[2] > i][0]][2] - 1))
    edit('generator-join', 'break_join', 'tokens', target('JUMP_FORWARD', 0, 1))
    if not legacy:
        # py_k82_break_join: a 3.8/3.9 break is an absolute jump; a
        # relative jump to the loop exit is not compiler output.
        edit('break-relative', 'break_join', 'first_bad',
             lambda ops, b: ops[[i for i, r in enumerate(ops) if r[0] == 'JUMP_ABSOLUTE' and r[2] > i][0]].__setitem__(0, 'JUMP_FORWARD'))
        # Not checked here: a relative forward jump to the loop exit outside a
        # K82 proof is recovered as `break` by the base driver as well; I12's
        # test_release_integration pins that shape (while-break-continue-else).
    # The suite end keeps its relative spelling (an absolute forward jump is a
    # 3.8 break, never an if suite end).
    edit('join-spelling', 'break_join', 'first_bad', rename('JUMP_FORWARD', 0, 'JUMP_ABSOLUTE'))
    edit('generator-join-spelling', 'break_join', 'tokens', rename('JUMP_FORWARD', 0, 'JUMP_ABSOLUTE'))
    # The loop keeps its own backward latch behind the statement.
    edit('generator-latch', 'break_join', 'tokens',
         lambda ops, b: ops[nth(ops, 'JUMP_ABSOLUTE', -1)].__setitem__(2, nth(ops, 'JUMP_ABSOLUTE', -1) - 3))
    # py_k82_constant_whiles: a literal while test is folded by the compiler.
    edit('literal-while-test', 'empty_arm', 'drain',
         lambda ops, b: ops[[i for i, r in enumerate(ops) if r[0] == 'LOAD_FAST'][0]].__setitem__(0, 'LOAD_CONST'),
         reason=WHILE)
    # Round 2: a folded binary test (`while 1 + 0:`) is not compiler output
    # on any release (3.6 peephole, 3.7-3.9 AST optimizer); `1 / 0` is.
    edit('folded-binary-test', 'folded_tests', 'div', rename('BINARY_TRUE_DIVIDE', 0, 'BINARY_ADD'), reason=WHILE)
    # `-1` and `'a' * 5` fold (within the 3.6 peephole and 3.7-3.9 AST limits).
    edit('folded-unary-test', 'folded_tests', 'neg',
         lambda ops, b: dict(co_consts=tuple(1 if x == 'a' else x for x in b.co_consts)), reason=WHILE)
    edit('folded-repeat-test', 'folded_tests', 'big',
         lambda ops, b: dict(co_consts=tuple(5 if x == 5000 else x for x in b.co_consts)), reason=WHILE)
    # py_k82_constant_whiles relaxes the tuple rule only where the peephole
    # pass was skipped: without the 255 byte the BUILD_TUPLE is refused.
    edit('optimized-defaults', 'unoptimized', '<module>',
         lambda ops, b: dict(co_lnotab=bytes(254 if x == 255 else x for x in b.co_lnotab)), reason=TUPLE)
    # The K82 tuple rule on every release: a tuple of a folded constant and a
    # literal is folded again.
    edit('literal-tuple-nested', 'empty_arm', 'nest', rename('LOAD_FAST', 0, 'LOAD_CONST'), reason=TUPLE)
    # py_k82_empty_arm_loop: the empty suite's jump keeps its relative
    # spelling, and nothing else enters it.
    edit('empty-jump-spelling', 'empty_arm', 'skip_marked', rename('JUMP_FORWARD', 0, 'JUMP_ABSOLUTE'))
    edit('empty-incoming', 'empty_arm', 'skip_marked', aim('POP_JUMP_IF_FALSE', 0, 'JUMP_FORWARD', 0))
    edit('empty-test-spelling', 'empty_arm', 'skip_marked', rename('POP_JUMP_IF_FALSE', 0, 'POP_JUMP_IF_TRUE'))
    # py_k82_break_join: the join is not the loop latch.
    edit('join-latch', 'break_join', 'first_bad',
         lambda ops, b: ops[nth(ops, 'JUMP_FORWARD')].__setitem__(2, latch(ops)))
    # The arm's constant loop completes when its latch falls through.
    edit('infinite-arm-latch', 'threaded_loop', 'forever',
         lambda ops, b: ops[latch(ops)].__setitem__(2, latch(ops) + 1))
    # The jump after the constant loop is the suite end (3.6/3.7 threaded,
    # 3.8/3.9 dead code); a moved target is not compiler output.
    edit('threaded-suite-end', 'threaded_loop', 'serve', target('JUMP_FORWARD', 0, -1))
    if legacy:
        # py_k82_threaded_end / threaded_pop: the SETUP_LOOP target equals the
        # jump behind the inaccessible POP_BLOCK.
        edit('threaded-setup', 'threaded_loop', 'serve', target('SETUP_LOOP', 0, -1))
        edit('threaded-pop', 'threaded_loop', 'serve', rename('POP_BLOCK', 0, 'NOP'))
        edit('threaded-end-spelling', 'threaded_loop', 'serve', rename('JUMP_FORWARD', 0, 'JUMP_ABSOLUTE'))
        edit('protected-threaded-setup', 'threaded_loop', 'guarded', target('SETUP_LOOP', 0, -1))
        edit('protected-threaded-pop', 'threaded_loop', 'guarded', rename('POP_BLOCK', -1, 'NOP'))
        # py_k82_infinite_arm: the constant loop never completes.
        edit('infinite-arm-setup', 'threaded_loop', 'forever', target('SETUP_LOOP', 0, 1))
        # py_k82_threaded_try: plain JUMP_ABSOLUTE exits after POP_BLOCK /
        # POP_EXCEPT, a header jump after the statement, no CONTINUE_LOOP.
        edit('try-normal-exit', 'threaded_try', 'attempt', target('JUMP_ABSOLUTE', 0, 1))
        edit('try-handler-exit', 'threaded_try', 'attempt', target('JUMP_ABSOLUTE', 1, 1))
        edit('try-handler-pop', 'threaded_try', 'attempt', rename('POP_EXCEPT', 0, 'NOP'))
        edit('try-continue-kind', 'threaded_try', 'attempt', rename('JUMP_ABSOLUTE', 0, 'CONTINUE_LOOP'),
             refuse=False)
        edit('else-normal-exit', 'threaded_try', 'keep_going', target('JUMP_FORWARD', 0, 1))
        edit('else-handler-exit', 'threaded_try', 'keep_going', target('JUMP_ABSOLUTE', 0, 1))
        edit('else-name-cleanup', 'threaded_try', 'keep_going', rename('END_FINALLY', 0, 'NOP'))
        edit('else-continue', 'threaded_try', 'settle', target('JUMP_ABSOLUTE', 1, 1))
        edit('terminal-handler', 'threaded_try', 'classify', rename('RETURN_VALUE', -2, 'POP_TOP'))
        # A jump still aimed at the continuation's unconditional jump.
        edit('else-continuation-target', 'threaded_try', 'settle',
             lambda ops, b: ops[nth(ops, 'POP_JUMP_IF_TRUE')].__setitem__(2, nth(ops, 'JUMP_ABSOLUTE', -2)))
        # py_k82_constant_whiles: a tuple display of literals is folded.
        edit('literal-tuple', 'threaded_try', 'classify',
             lambda ops, b: ops[[i for i, r in enumerate(ops) if r[0] == 'BUILD_TUPLE'][0] - 2].__setitem__(0, 'LOAD_CONST'),
             reason=TUPLE)
        # The with-else normal exit keeps JUMP_FORWARD; the named handler's
        # cleanup keeps its STORE_FAST/DELETE_FAST order.
        edit('else-exit-spelling', 'threaded_try', 'keep_going', rename('JUMP_FORWARD', 0, 'JUMP_ABSOLUTE'))
        def swap_cleanup(ops, b):
            i, j = nth(ops, 'STORE_FAST', 2), nth(ops, 'DELETE_FAST', 0)
            ops[i], ops[j] = ops[j], ops[i]
        edit('else-name-order', 'threaded_try', 'keep_going', swap_cleanup)
        # dead_jump: the inaccessible jump keeps JUMP_ABSOLUTE and nothing
        # jumps to it.
        edit('dead-jump-spelling', 'threaded_try', 'drain', rename('JUMP_ABSOLUTE', 1, 'JUMP_FORWARD'))
        edit('dead-jump-incoming', 'threaded_try', 'drain', aim('POP_JUMP_IF_FALSE', 0, 'JUMP_ABSOLUTE', 1))
        edit('try-stack', 'threaded_try', 'worker', lambda ops, b: dict(co_stacksize=b.co_stacksize + 1))
        # A jump that still names the continuation is accepted only when it
        # is inaccessible (the peephole pass threads it one step only).
        edit('live-continuation-jump', 'threaded_try', 'drain', rename('JUMP_ABSOLUTE', 0, 'NOP'))
    print(json.dumps(dict(release=tag, cases=len(records),
                          refusals=sum(not r['case'].startswith('fixture-') for r in records))))


if __name__ == '__main__':
    main()

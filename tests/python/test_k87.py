# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K87 legacy (3.6-3.9) protected decisions and arms: fixtures, snapshots and
one-fact refusals. Compile/compare only; nothing here executes a decompiled or
compiled body."""
import argparse, json, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support

# Fixtures that every object of must verify, per release.
COMPLETE = {
    'decisions': ('py36', 'py37', 'py38', 'py39'),
    'protected_arms': ('py36', 'py37'),
    'finally_tails': (),
    'with_exits': ('py36', 'py37', 'py39'),
    'loop_handlers': (),
    'module_tail': ('py36', 'py37', 'py38'),
    'module_tail_if': ('py36', 'py37', 'py38', 'py39'),
    'dead_source': ('py36', 'py37'),
    'loop_returns': ('py36', 'py37'),
    'finally_empty': ('py36', 'py37'),
}
# Objects each fixture must recover on a release where it is not complete.
_K87_FINALLY = ('reload_cache', 'reload_and_log', 'reload_typed', 'close_strict', 'close_checked', 'commit', 'commit_last',
                'release', 'release_typed', 'release_nested')
STRUCTURED = {
    ('protected_arms', 'py38'): ('descriptor', 'store'),
    ('finally_tails', 'py36'): _K87_FINALLY,
    ('finally_tails', 'py37'): _K87_FINALLY,
    ('finally_tails', 'py38'): ('reload_cache', 'reload_and_log', 'reload_typed'),
    ('with_exits', 'py38'): ('refuse', 'refuse_named'),
    ('dead_source', 'py38'): ('serve', 'drain'),
    ('finally_empty', 'py38'): ('run_guarded',),
}


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--probe', action='store_true', help='print every edit outcome instead of asserting refusals')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    minor = sys.version_info[1]
    records = []
    baseline = {}

    def check(label, code, refuse=None, complete=False, child=None, source=None):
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
        if child:
            refused = support.entry(unit, child)
            if a.probe:
                print('%-28s %-9s %s' % (label, refused['outcome'], refused.get('reason') or ''))
            elif refuse:
                assert refused['outcome'] in ('fallback', 'failed'), row
            elif refuse is False:
                assert refused['outcome'] == 'structured', row
            # A child edit leaves the module and the untouched siblings as the
            # fixture had them.
            assert support.entry(unit, '<module>')['outcome'] == 'structured', row
            for o in verdict['code_objects']:
                if '-> ' + child not in o['path']:
                    assert o['status'] == baseline[source].get(o['path']), (o, row)
        return unit, output, verdict

    roots = {}
    for source in sorted((HERE / 'k87/sources').glob('*.py')):
        code = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
        roots[source.stem] = code
        unit, output, verdict = check('fixture-' + source.stem, code, complete=tag in COMPLETE[source.stem])
        for name in STRUCTURED.get((source.stem, tag), ()):
            assert support.entry(unit, name)['outcome'] == 'structured', (source.stem, name)
        baseline[source.stem] = {o['path']: o['status'] for o in verdict['code_objects']}
        snapshot = HERE / 'k87/expected' / tag / source.name
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        assert snapshot.read_bytes() == output.read_bytes(), str(snapshot)

    def edit(label, source, name, change, refuse=True):
        root = roots[source]
        body = support.child(root, name)
        ops = support.decode(body)
        fields = change(ops, body)
        if fields is None:
            fields = dict(co_code=support.assemble(ops))
        body = support.changed(body, **fields)
        check(label, support.with_child(root, name, body), refuse=refuse, child=name, source=source)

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

    def aim(name, n, at):
        def mutate(ops, body):
            ops[nth(ops, name, n)][2] = at(ops)
        return mutate

    def extended(pick):
        # An EXTENDED_ARG 0 prefix in front of one instruction: layout history
        # of the 3.6/3.7 peephole pass (it never shrinks an argument), which no
        # source spelling reproduces. Jumps to the instruction name the prefix.
        def mutate(ops, body):
            at = pick(ops)
            for r in ops:
                if r[2] is not None and r[2] > at:
                    r[2] += 1
            ops.insert(at, ['EXTENDED_ARG', 0, None])
        return mutate

    setup = 'SETUP_EXCEPT' if minor < 8 else 'SETUP_FINALLY'
    legacy_match = minor < 9  # COMPARE_OP 10 is the exception match up to 3.8

    def compare(ops, arg):
        return [i for i, r in enumerate(ops) if r[0] == 'COMPARE_OP' and r[1] == arg]

    # ---- py_k87_legacy_decision: the decision span proves itself ----
    if legacy_match:
        # An exception-match comparison inside the decision is handler
        # machinery, never a decision term.
        def match_term(ops, body):
            ops[compare(ops, 3)[0]][1] = 10
        edit('decision-match', 'decisions', 'refresh', match_term)
    # A handler that starts inside the decision is a second entry into it.
    edit('handler-in-decision', 'decisions', 'any_flag',
         aim(setup, 0, lambda ops: [i for i, r in enumerate(ops) if r[0] == 'LOAD_FAST' and r[1] == 1][0]))
    edit('handler-in-nested', 'decisions', 'nested_flag',
         aim(setup, 0, lambda ops: [i for i, r in enumerate(ops) if r[0] == 'LOAD_FAST' and r[1] == 2][0]))
    # The try block left open over the decision: the span no longer has one
    # protecting block of its own spelling.
    edit('decision-protected', 'decisions', 'any_flag', rename('POP_BLOCK', 0, 'NOP'))
    # The decision's own edges.
    edit('decision-target', 'decisions', 'any_flag', target('POP_JUMP_IF_TRUE', 0, 1))
    if legacy_match:
        # A conditional jump aimed at an unconditional jump (the handler's
        # match test names the clause's exit jump) is not what the peephole
        # pass leaves: the object keeps the older refusal (K66 sweep row
        # protected_decisions.module_details ["jump", 18, 61] on 3.6).
        def unthreaded_match(ops, body):
            test = [i for i, r in enumerate(ops) if r[0] == 'COMPARE_OP' and r[1] == 10][0] + 1
            ops[test][2] = [i for i, r in enumerate(ops) if r[0] == 'POP_EXCEPT'][0] + 1
        edit('match-to-jump', 'decisions', 'any_flag', unthreaded_match)
        def guard_to_jump(ops, body):
            first = [i for i, r in enumerate(ops) if r[0] == 'POP_JUMP_IF_TRUE'][0]
            ops[first][2] = [i for i, r in enumerate(ops) if r[0] == 'JUMP_FORWARD'][0]
        edit('decision-to-jump', 'decisions', 'any_flag', guard_to_jump)
        # The sweep row itself, on K76's fixture: `if pkg:` aimed at the jump
        # behind the handler (the compiler names that jump's target). With the
        # K87 decision proof the object's other statements are recovered; the
        # object-wide threading check keeps it refused.
        k76 = HERE / 'k76/fixtures/protected_decisions.py'
        roots['k76_protected'] = compile(k76.read_bytes(), str(k76), 'exec', dont_inherit=True, optimize=0)
        unit, output, verdict = check('fixture-k76_protected', roots['k76_protected'])
        baseline['k76_protected'] = {o['path']: o['status'] for o in verdict['code_objects']}
        def pkg_to_jump(ops, body):
            test = [i for i, r in enumerate(ops) if r[0] == 'UNPACK_SEQUENCE'][0] + 5
            assert ops[test][0] == 'POP_JUMP_IF_FALSE', ops[test]
            ops[test][2] = [i for i, r in enumerate(ops) if r[0] == 'END_FINALLY'][0] + 1
        edit('k76-pkg-to-jump', 'k76_protected', 'module_details', pkg_to_jump, refuse=True if minor == 6 else None)
    edit('loop-decision-target', 'decisions', 'all_terms', target('POP_JUMP_IF_FALSE', -2, 1))
    if minor <= 7:
        # py_k87_legacy_decision / py_k87_threaded_target keep two-byte
        # spellings on 3.6/3.7.
        edit('decision-extended', 'decisions', 'refresh',
             extended(lambda ops: [i for i, r in enumerate(ops) if r[0] == 'LOAD_FAST' and r[1] == 2][0]))
        edit('loop-decision-extended', 'decisions', 'all_terms',
             extended(lambda ops: [i for i, r in enumerate(ops) if r[0] == 'LOAD_FAST' and r[1] == 2][0]))
        edit('threaded-extended', 'protected_arms', 'store',
             extended(lambda ops: [i for i, r in enumerate(ops) if r[0] == 'LOAD_FAST' and r[1] == 1][0]))
    if 7 <= minor <= 8:
        # py_k87_jump_not: an inverted jump over an identity test is not how
        # the compiler spells `not` (it emits `is not`); such an edit is
        # refused or recovered as an equivalent spelling, never accepted
        # wrongly.
        def identity_not(ops, body):
            i = compare(ops, 3)[0]
            ops[i][1] = 8
            ops[i + 1][0] = 'POP_JUMP_IF_FALSE' if ops[i + 1][0] == 'POP_JUMP_IF_TRUE' else 'POP_JUMP_IF_TRUE'
        edit('identity-not', 'decisions', 'refresh', identity_not, refuse=None)
        # The same over membership.
        def membership_not(ops, body):
            i = compare(ops, 3)[0]
            ops[i][1] = 6
            ops[i + 1][0] = 'POP_JUMP_IF_FALSE' if ops[i + 1][0] == 'POP_JUMP_IF_TRUE' else 'POP_JUMP_IF_TRUE'
        edit('membership-not', 'decisions', 'refresh', membership_not, refuse=None)
    if minor <= 8:
        # ---- py_k87_protected_join: the arm reaches its join through the dispatch ----
        # The arm's exit jump behind the dispatch END_FINALLY names the join.
        edit('arm-exit-target', 'protected_arms', 'descriptor', target('JUMP_FORWARD', -1, 1))
        # A handler that does not leave the function falls into the arm exit.
        edit('handler-completes', 'protected_arms', 'descriptor', rename('RETURN_VALUE', 1, 'POP_TOP'))
        # The handler of the try lies outside the arm.
        edit('handler-outside-arm', 'protected_arms', 'descriptor',
             aim(setup, 0, lambda ops: nth(ops, 'JUMP_FORWARD', -1) + 1))
        # ---- py_k87_threaded_target: the inner test threaded one hop ----
        # The unthreaded spelling (the test names the arm's exit jump) is the
        # form the pass rewrites.
        def unthreaded(ops, body):
            test = nth(ops, 'POP_JUMP_IF_FALSE', 1)
            skip = [i for i, r in enumerate(ops) if r[0] in ('JUMP_FORWARD', 'JUMP_ABSOLUTE') and i > test
                    and r[2] == ops[test][2]][-1]
            ops[test][2] = skip
        edit('threaded-unthreaded', 'protected_arms', 'store', unthreaded)
        edit('threaded-far', 'protected_arms', 'store', target('POP_JUMP_IF_FALSE', 1, 1))
        # The other test sense is another source (`if not save`): refused or verified.
        edit('threaded-sense', 'protected_arms', 'store', rename('POP_JUMP_IF_FALSE', 1, 'POP_JUMP_IF_TRUE'), refuse=None)
        edit('threaded-handler-outside', 'protected_arms', 'store',
             aim(setup, 0, lambda ops: ops[nth(ops, 'POP_JUMP_IF_FALSE', 0)][2]))
    if minor <= 7:
        # ---- K87 unreachable-block provenance: chained runs, finally suites ----
        # The inner handler chain's unreachable END_FINALLY in front of the
        # outer one: either spelling changed is not the compiler's epilogue.
        edit('nested-epilogue-nop', 'finally_tails', 'reload_cache', rename('END_FINALLY', 0, 'NOP'))
        edit('nested-exit-target', 'finally_tails', 'reload_cache', target('JUMP_FORWARD', -1, 1))
        # A finally suite that cannot reach its end: its unreachable
        # END_FINALLY moved behind the module exit is not its epilogue.
        edit('finally-raise-epilogue', 'finally_tails', 'close_strict', rename('END_FINALLY', 0, 'NOP'))
        edit('finally-raise-setup', 'finally_tails', 'close_strict', target('SETUP_FINALLY', 0, 1))
        # ---- py_k87_finally_else: both exits of the else suite are present ----
        edit('finally-else-exit', 'finally_tails', 'commit', target('JUMP_FORWARD', 1, 1))
        edit('finally-else-body-exit', 'finally_tails', 'commit', target('JUMP_FORWARD', 0, 1))
        # ---- py_k87_finally_handler: the handler lies inside the finally suite ----
        edit('finally-handler-outside', 'finally_tails', 'release',
             aim('SETUP_EXCEPT', 0, lambda ops: nth(ops, 'END_FINALLY', -1)))
        edit('finally-handler-exit', 'finally_tails', 'release', target('JUMP_FORWARD', -1, 1))
        # ---- py_k87_setup_in_suite: a with block inside a bare-handler try ----
        edit('setup-in-suite-target', 'with_exits', 'guarded', target('SETUP_WITH', 0, 1))
        edit('setup-in-suite-handler', 'with_exits', 'guarded', target('SETUP_EXCEPT', 0, 1))
    if minor <= 8:
        # ---- py_k87_dead_split: source behind a loop that never ends ----
        # Only an instruction that starts a line begins dead source; the loop
        # epilogue in front of it keeps the provenance proof.
        edit('dead-source-latch', 'dead_source', 'serve', target('JUMP_ABSOLUTE', -1, 1))
        if minor <= 7:
            edit('dead-source-loop-end', 'dead_source', 'serve', target('SETUP_LOOP', 0, 1))
            edit('dead-source-loop-exit', 'dead_source', 'drain', target('SETUP_LOOP', 0, 2))
            edit('dead-source-epilogue', 'dead_source', 'drain', rename('POP_BLOCK', -1, 'NOP'))

        # Code behind a forward jump is the other arm of a moved branch edge.
        edit('dead-source-forward', 'dead_source', 'classify',
             aim('POP_JUMP_IF_FALSE', 0, lambda ops: nth(ops, 'JUMP_FORWARD', 0)))
        # A conditional aimed at the loop latch (unthreaded) leaves the loop tail dead.
        edit('dead-source-unthreaded', 'dead_source', 'first_line',
             aim('POP_JUMP_IF_FALSE', 0, lambda ops: nth(ops, 'JUMP_ABSOLUTE', -1)))
        def unmarked(ops, body):
            # The line marker of the dead `print` call removed: the call
            # belongs to the line of the loop body in front of it.
            at = 2 * nth(ops, 'LOAD_GLOBAL', -1)
            table, address, out = body.co_lnotab, 0, bytearray()
            for i in range(0, len(table), 2):
                address += table[i]
                if address == at and table[i + 1]:
                    if i + 2 < len(table):
                        out += bytes((0, 0))
                    continue
                out += table[i:i + 2]
            assert bytes(out) != table
            return dict(co_lnotab=bytes(out))
        edit('dead-source-unmarked', 'dead_source', 'serve', unmarked)
        edit('dead-source-break', 'dead_source', 'drain', aim('JUMP_ABSOLUTE', -1, lambda ops: nth(ops, 'LOAD_FAST', -2)))
    if minor <= 7:
        # ---- py_k87_for_latch / py_k87_closed_setup / py_k87_handler_return_end ----
        # A for loop whose try suite always returns: its inaccessible latch is
        # the only edge back, the try has no POP_BLOCK, and the bare handler
        # ends at that latch.
        edit('loop-return-latch', 'loop_returns', 'first_ok', target('JUMP_ABSOLUTE', -1, 1))
        edit('loop-return-latch-back', 'loop_returns', 'first_ok', target('JUMP_ABSOLUTE', -1, -1))
        edit('loop-return-handler', 'loop_returns', 'first_ok', target('SETUP_EXCEPT', 0, 1))
        edit('loop-return-handler-far', 'loop_returns', 'first_ok',
             aim('SETUP_EXCEPT', 0, lambda ops: nth(ops, 'POP_BLOCK', -1)))
        edit('loop-return-exit', 'loop_returns', 'first_ok', target('FOR_ITER', 0, 1))
        edit('loop-return-raise', 'loop_returns', 'first_logged', rename('RETURN_VALUE', 0, 'RAISE_VARARGS'))
        edit('loop-return-pop', 'loop_returns', 'first_size', rename('POP_BLOCK', -1, 'NOP'))
        edit('loop-return-setup', 'loop_returns', 'first_size', rename('SETUP_EXCEPT', 0, 'SETUP_FINALLY'))
    print(json.dumps(dict(release=tag, cases=len(records),
                          refusals=sum(not r['case'].startswith('fixture-') for r in records))))


if __name__ == '__main__':
    main()

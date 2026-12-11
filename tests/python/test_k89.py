# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K89 legacy (3.6-3.9) competitor-only shapes: fixtures, snapshots and one-fact
refusals. Compile/compare only; nothing here executes a decompiled or compiled
body."""
import argparse, json, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support

# Fixtures that every object of must verify, per release.
COMPLETE = {
    'finally_calls': ('py36', 'py37', 'py38'),
    'async_loops': ('py36', 'py37', 'py38', 'py39'),
    'loop_latch': ('py36', 'py37'),
    'dead_tails': ('py36', 'py37', 'py38'),
}
# Objects each fixture must recover on a release where it is not complete.
STRUCTURED = {
    ('finally_calls', 'py39'): ('call_return', 'guarded_return', 'value_return', 'nested_closed', 'closed_handler'),
    ('loop_latch', 'py38'): ('scan_plain', 'scan_nested_loop', 'poll'),
    ('loop_latch', 'py39'): ('scan_plain', 'scan_nested_loop', 'poll'),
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
            assert support.entry(unit, '<module>')['outcome'] == 'structured', row
            for o in verdict['code_objects']:
                if '-> ' + child not in o['path']:
                    assert o['status'] == baseline[source].get(o['path']), (o, row)
        return unit, output, verdict

    roots = {}
    for source in sorted((HERE / 'k89/sources').glob('*.py')):
        code = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
        roots[source.stem] = code
        unit, output, verdict = check('fixture-' + source.stem, code, complete=tag in COMPLETE[source.stem])
        for name in STRUCTURED.get((source.stem, tag), ()):
            assert support.entry(unit, name)['outcome'] == 'structured', (source.stem, name)
        baseline[source.stem] = {o['path']: o['status'] for o in verdict['code_objects']}
        snapshot = HERE / 'k89/expected' / tag / source.name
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

    def drop(name, n):
        # The instruction removed; jumps behind it move with the code.
        def mutate(ops, body):
            at = nth(ops, name, n)
            del ops[at]
            for r in ops:
                if r[2] is not None and r[2] > at:
                    r[2] -= 1
        return mutate

    if minor == 8:
        # ---- py_k89_calls: `POP_BLOCK; CALL_FINALLY h; RETURN_VALUE` ----
        # The call must run the final suite of the try it closes.
        edit('call-target', 'finally_calls', 'call_return', target('CALL_FINALLY', 0, 1))
        edit('call-target-guarded', 'finally_calls', 'guarded_return', target('CALL_FINALLY', 0, 1))
        # The block it leaves is popped first.
        edit('call-unpopped', 'finally_calls', 'guarded_return', rename('POP_BLOCK', 0, 'POP_TOP'))
        # Control returns to the statement's own exit.
        edit('call-continuation', 'finally_calls', 'guarded_return', rename('RETURN_VALUE', 0, 'POP_TOP'))
        # No other path enters the call or its continuation.
        edit('call-entered', 'finally_calls', 'guarded_return',
             aim('POP_JUMP_IF_FALSE', 0, lambda ops: nth(ops, 'CALL_FINALLY', 0)))
        edit('call-entered-return', 'finally_calls', 'guarded_return',
             aim('POP_JUMP_IF_FALSE', 0, lambda ops: nth(ops, 'CALL_FINALLY', 0) + 1))
        # A return that skips the final suite has no source spelling.
        edit('call-dropped', 'finally_calls', 'guarded_return', drop('CALL_FINALLY', 0))
        edit('call-dropped-last', 'finally_calls', 'call_return', drop('CALL_FINALLY', 0))
        # The call while an inner try/except is still open (its handler
        # moved behind the call) does not close the finally block.
        edit('call-inner-open', 'finally_calls', 'closed_handler',
             aim('SETUP_FINALLY', 1, lambda ops: nth(ops, 'CALL_FINALLY', 0) + 1))
        edit('call-inner-finally-open', 'finally_calls', 'nested_closed', target('SETUP_FINALLY', 1, 6))
        # A call that skips the first instruction of the final suite.
        edit('call-suite-middle', 'finally_calls', 'nested_closed', target('CALL_FINALLY', 0, 2))
        # ---- py_k89_suite_try: the try/except inside the final suite ----
        edit('suite-try-end', 'finally_calls', 'handler_in_final', rename('END_FINALLY', 1, 'POP_TOP'))
        edit('suite-try-target', 'finally_calls', 'handler_in_final', target('SETUP_FINALLY', 1, 1))
        edit('suite-try-call', 'finally_calls', 'return_and_handler', target('CALL_FINALLY', 0, 2))
    # ---- py_k89_else_latch / py_k89_latch_join / py_k89_loop_join ----
    # The nested arm's one-hop jump must name the loop latch itself.
    edit('latch-hop-target', 'loop_latch', 'scan_plain', target('JUMP_ABSOLUTE', 0, 1))
    edit('latch-hop-before', 'loop_latch', 'scan_nested_loop', target('JUMP_ABSOLUTE', 0, -1))
    # The latch is a jump to the loop header.
    edit('latch-retarget', 'loop_latch', 'scan_plain', target('JUMP_ABSOLUTE', -1, 1))
    # The enclosing arm's exit must be the threaded jump to the header;
    # other spellings are refused or recovered as what they are.
    edit('latch-arm-exit', 'loop_latch', 'scan_plain', target('JUMP_ABSOLUTE', 1, 1))
    edit('latch-arm-exit-latch', 'loop_latch', 'scan_plain',
         aim('JUMP_ABSOLUTE', 1, lambda ops: nth(ops, 'JUMP_ABSOLUTE', -1)), refuse=None)
    edit('latch-hop-header', 'loop_latch', 'scan_plain',
         aim('JUMP_ABSOLUTE', 0, lambda ops: ops[nth(ops, 'JUMP_ABSOLUTE', -1)][2]), refuse=None)
    # py_k89_threaded_latch: the inner test names the latch itself.
    edit('latch-test-target', 'loop_latch', 'scan_any', target('POP_JUMP_IF_FALSE', 1, 1))
    edit('latch-test-before', 'loop_latch', 'scan_any', target('POP_JUMP_IF_FALSE', 1, -1))
    edit('latch-test-header', 'loop_latch', 'scan_any',
         aim('POP_JUMP_IF_FALSE', 1, lambda ops: ops[nth(ops, 'JUMP_ABSOLUTE', -1)][2]), refuse=None)
    edit('latch-test-sense', 'loop_latch', 'scan_any', rename('POP_JUMP_IF_FALSE', 1, 'POP_JUMP_IF_TRUE'), refuse=None)
    if minor <= 7:
        # Paths of the protected else suite: each reaches the latch or the header.
        edit('latch-try-exit', 'loop_latch', 'scan', target('JUMP_ABSOLUTE', 2, 1))
        edit('latch-handler-exit', 'loop_latch', 'scan', target('JUMP_ABSOLUTE', 3, 1))
        edit('latch-handler-setup', 'loop_latch', 'scan', target('SETUP_EXCEPT', 0, 1))
        edit('latch-handler-break', 'loop_latch', 'scan', rename('JUMP_ABSOLUTE', 3, 'BREAK_LOOP'))
    if minor <= 8:
        # ---- py_k89_dead_resume: dead statements behind raise/return ----
        def unmarked(pick):
            # The line marker of the dead statement removed: it belongs to
            # the line of the terminal statement in front of it.
            def mutate(ops, body):
                at = 2 * pick(ops)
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
            return mutate
        edit('dead-unmarked', 'dead_tails', 'check', unmarked(lambda ops: nth(ops, 'STORE_FAST', 0) - 1))
        edit('dead-unmarked-call', 'dead_tails', 'stop', unmarked(lambda ops: nth(ops, 'RAISE_VARARGS', 0) + 1))
        # A jump into the dead statement makes it live: refused or recovered as what it is.
        edit('dead-entered', 'dead_tails', 'check', aim('POP_JUMP_IF_TRUE', 0, lambda ops: nth(ops, 'STORE_FAST', 0) - 1),
             refuse=None)
        # The terminal statement in front is a return instead: refused or recovered.
        edit('dead-after-return', 'dead_tails', 'stop', rename('RAISE_VARARGS', 0, 'RETURN_VALUE'), refuse=None)
    if minor in (8, 9):
        # ---- py_k89_async_for and the END_ASYNC_FOR stack peak ----
        edit('async-for-target', 'async_loops', 'drain', target('SETUP_FINALLY', 0, -1))
        edit('async-for-exit', 'async_loops', 'drain_else', target('SETUP_FINALLY', 0, 1))
        edit('async-for-stacksize', 'async_loops', 'drain',
             lambda ops, body: dict(co_stacksize=body.co_stacksize + 1))
        edit('async-for-stacksize-low', 'async_loops', 'drain',
             lambda ops, body: dict(co_stacksize=body.co_stacksize - 1))
        # The loop latch in front of END_ASYNC_FOR moved into the body (K66 sweep row).
        edit('async-for-latch', 'async_loops', 'drain_else',
             aim('JUMP_ABSOLUTE', -1, lambda ops: nth(ops, 'POP_JUMP_IF_FALSE', 0) + 1))
    print(json.dumps(dict(release=tag, cases=len(records),
                          refusals=sum(not r['case'].startswith('fixture-') for r in records))))


if __name__ == '__main__':
    main()

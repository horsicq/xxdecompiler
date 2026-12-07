# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K77 controls and single-fact edits.

k77/suspended (3.6-3.8): generators, coroutines and asynchronous generators that
suspend below a with or try/finally statement.
k77/sources (3.6/3.7): tests and handler exits that the peephole pass threaded to
a loop header across complete try/with statements, and `for` loops whose only
routes back to FOR_ITER run through exception handlers.

Every control must be recovered completely and verify strictly. Every edit
changes one fact of the compiled function and must be refused or verify
strictly; the edits marked required must be refused. Nothing here is imported
or executed."""
import argparse, collections, json, opcode, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_k40_legacy import changed, child, with_child, decode, assemble, write_pyc, run, verdict, entry
MINOR = sys.version_info[1]
HAS = opcode.opmap.__contains__
SETUPS = tuple(n for n in ('SETUP_EXCEPT', 'SETUP_FINALLY', 'SETUP_WITH') if HAS(n))
BLOCKS = SETUPS + tuple(n for n in ('SETUP_LOOP', 'POP_BLOCK', 'POP_EXCEPT', 'END_FINALLY', 'WITH_CLEANUP_START',
                                    'WITH_CLEANUP_FINISH', 'BEGIN_FINALLY', 'CALL_FINALLY', 'POP_FINALLY') if HAS(n))
TESTS = ('POP_JUMP_IF_FALSE', 'POP_JUMP_IF_TRUE')
PLAIN = ('JUMP_ABSOLUTE', 'JUMP_FORWARD')


def shifted(rows, at, extra):
    """Insert rows in front of index `at`; targets at or behind it move."""
    fresh = [x[:] for x in rows]
    for r in fresh:
        if r[2] is not None and r[2] >= at:
            r[2] += len(extra)
    fresh[at:at] = [list(x) for x in extra]
    return fresh


def mutations(root):
    """(label, code, required refusal)."""
    c = child(root, 'f')
    rows = decode(c)
    headers = set(i for i, r in enumerate(rows) if r[0] == 'FOR_ITER')
    headers |= set(i + 1 for i, r in enumerate(rows) if r[0] == 'SETUP_LOOP')
    for i, row in enumerate(rows):
        edits = []
        if row[0] in BLOCKS:
            edits.append(('erased', 'NOP', 0, None, True))
            if row[0] in SETUPS:
                for name in SETUPS:
                    if name != row[0]:
                        edits.append(('setup-' + name, name, row[1], row[2], False))
        if row[2] is not None:
            for delta in (-1, 1):
                t = row[2] + delta
                forward = row[0] in ('JUMP_FORWARD', 'FOR_ITER') or row[0].startswith('SETUP_')
                if 0 <= t < len(rows) and (not forward or t > i):
                    edits.append(('target%+d' % delta, row[0], row[1], t, row[0] == 'CONTINUE_LOOP'))
        if row[0] in TESTS:
            other = TESTS[row[0] == TESTS[0]]
            edits.append(('test-sense', other, row[1], row[2], False))
            if row[2] in headers and row[2] <= i:
                # The unthreaded spelling: the test names the jump it was threaded through.
                for j in range(i + 1, len(rows)):
                    if rows[j][0] == 'JUMP_ABSOLUTE' and rows[j][2] == row[2]:
                        edits.append(('unthreaded-%03d' % j, row[0], row[1], j, True))
                # A value-keeping test has another stack depth at the header.
                for name in ('JUMP_IF_FALSE_OR_POP', 'JUMP_IF_TRUE_OR_POP'):
                    edits.append(('keep-' + name, name, row[1], row[2], True))
        if row[0] == 'JUMP_ABSOLUTE' and row[2] is not None and row[2] <= i:
            if HAS('CONTINUE_LOOP'):
                edits.append(('back-as-continue', 'CONTINUE_LOOP', row[1], row[2], False))
            for j in range(i + 1, len(rows)):
                if rows[j][0] == 'JUMP_ABSOLUTE' and rows[j][2] == row[2]:
                    edits.append(('unthreaded-%03d' % j, 'JUMP_FORWARD', 0, j, True))
            # The same exit left on the last jump to that header (the loop latch), in both spellings.
            last = max((j for j in range(i + 1, len(rows)) if rows[j][0] == 'JUMP_ABSOLUTE' and rows[j][2] == row[2]), default=None)
            if last is not None:
                edits.append(('unthreaded-absolute-%03d' % last, 'JUMP_ABSOLUTE', 0, last, True))
            for other in sorted(headers - {row[2]}):
                if other <= i:
                    edits.append(('other-header-%03d' % other, row[0], row[1], other, False))
        if row[0] == 'CONTINUE_LOOP':
            edits.append(('continue-as-jump', 'JUMP_ABSOLUTE', row[1], row[2], True))
        if row[0] in ('YIELD_VALUE', 'YIELD_FROM'):
            other = 'YIELD_FROM' if row[0] == 'YIELD_VALUE' else 'YIELD_VALUE'
            edits.append(('suspension-kind', other, 0, None, False))
            edits.append(('suspension-erased', 'NOP' if row[0] == 'YIELD_VALUE' else 'POP_TOP', 0, None, False))
        if row[0] in ('GET_AWAITABLE', 'GET_YIELD_FROM_ITER'):
            edits.append(('awaitable-erased', 'NOP', 0, None, False))
            other = 'GET_YIELD_FROM_ITER' if row[0] == 'GET_AWAITABLE' else 'GET_AWAITABLE'
            edits.append(('awaitable-kind', other, 0, None, False))
        if row[0] == 'RETURN_VALUE' and i + 1 < len(rows) and any(r[0] in SETUPS and r[2] == i + 1 for r in rows):
            edits.append(('return-as-pop', 'POP_TOP', 0, None, True))
        if row[0] == 'COMPARE_OP' and row[1] == 10:
            edits.append(('match-operand', row[0], 2, None, True))
        if row[0] == 'POP_TOP' and i and rows[i - 1][0] == 'POP_TOP':
            edits.append(('saved-exception', 'NOP', 0, None, True))
        for label, name, arg, target, required in edits:
            fresh = [x[:] for x in rows]
            fresh[i] = [name, arg, target]
            try:
                code = assemble(fresh)
            except AssertionError:
                continue
            yield '%03d-%s' % (i, label), with_child(root, 'f', changed(c, co_code=code)), required
    for i, row in enumerate(rows):
        # One block close more in front of a suspension, a loop exit or a back edge.
        if row[0] in ('YIELD_VALUE', 'YIELD_FROM', 'BREAK_LOOP', 'CONTINUE_LOOP') or (row[0] == 'JUMP_ABSOLUTE' and row[2] is not None and row[2] <= i):
            for name in ('POP_BLOCK', 'POP_EXCEPT'):
                yield '%03d-extra-%s' % (i, name), with_child(root, 'f', changed(c, co_code=assemble(shifted(rows, i, [[name, 0, None]])))), True
        # A suspension moved out of its block: the block is closed in front of it and reopened is not expressible,
        # so only the close is moved behind the suspension's statement.
        if row[0] == 'POP_BLOCK' and i >= 2 and rows[i - 1][0] == 'POP_TOP' and rows[i - 2][0] in ('YIELD_VALUE', 'YIELD_FROM'):
            fresh = [x[:] for x in rows]
            fresh[i - 1], fresh[i] = fresh[i], fresh[i - 1]
            yield '%03d-close-before-pop' % i, with_child(root, 'f', changed(c, co_code=assemble(fresh))), True
        # A POP_BLOCK in front of the return that ends a protected body.
        if row[0] == 'RETURN_VALUE' and any(r[0] in SETUPS and r[2] == i + 1 for r in rows):
            yield '%03d-pop-before-return' % i, with_child(root, 'f', changed(c, co_code=assemble(shifted(rows, i, [['POP_BLOCK', 0, None]])))), True
    for delta in (-1, 1):
        yield 'stack%+d' % delta, with_child(root, 'f', changed(c, co_stacksize=c.co_stacksize + delta)), True
    for flag in (1, 2, 0x20, 0x80, 0x200):
        # `async def` around the same body is another valid program: the coroutine bits must verify when accepted.
        yield 'flag%x' % flag, with_child(root, 'f', changed(c, co_flags=c.co_flags ^ flag)), flag < 0x80
    yield 'unused-constant', with_child(root, 'f', changed(c, co_consts=c.co_consts + (9137,))), True


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--explore', action='store_true')
    p.add_argument('--only')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    expected = HERE / 'k77/expected' / ('py3%d' % MINOR)
    if a.update_snapshots:
        expected.mkdir(parents=True, exist_ok=True)
    records, bad = [], []

    def check(name, code, positive, required=False):
        pyc, out = a.work / (name + '.pyc'), a.work / (name + '.py')
        write_pyc(pyc, code)
        u = run(a.driver, pyc, out)
        v = verdict(code, u, out)
        f = entry(u, 'f')
        failures = []
        if v['status'] not in ('verified', 'incomplete') or any(x['status'] == 'mismatch' for x in v['code_objects']):
            failures.append('strict mismatch or compilation failure')
        if positive and (not u['complete'] or v['status'] != 'verified'):
            failures.append('control not complete')
        if required and f['outcome'] == 'structured':
            failures.append('required refusal accepted')
        records.append(dict(case=name, kind='control' if positive else 'required refusal' if required else 'single-fact edit',
                            outcome=f['outcome'], reason=f.get('reason', ''), status=v['status'], failures=failures))
        if failures:
            bad.append(dict(case=name, failures=failures, unit=u, comparison=v))
            print('BAD', name, failures, f.get('reason', ''), flush=True)
        if positive and not failures:
            report = a.work / (name + '.unit.json')
            report.write_text(json.dumps(u))
            cli = subprocess.run([sys.executable, '-I', '-B', str(HERE / 'compare_code.py'), '--original', str(pyc), '--source', str(out),
                                  '--unit-report', str(report), '--json'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60,
                                 creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            assert not cli.returncode, (name, cli.stdout, cli.stderr)
        return out

    groups = ['suspended'] + (['sources'] if MINOR <= 7 else [])
    for group in groups:
        for fixture in sorted((HERE / 'k77' / group).glob('*.py')):
            if a.only and a.only not in fixture.stem:
                continue
            code = compile(fixture.read_bytes(), fixture.name, 'exec', dont_inherit=True, optimize=0)
            names = [row[0] for row in decode(child(code, 'f'))]
            assert any(n in names for n in SETUPS), fixture
            if group == 'suspended':
                assert 'YIELD_VALUE' in names or 'YIELD_FROM' in names, fixture
            stem = group + '-' + fixture.stem
            out = check(stem, code, True)
            snapshot = expected / (group + '-' + fixture.name)
            if a.update_snapshots:
                snapshot.write_bytes(out.read_bytes())
            if snapshot.exists():
                assert snapshot.read_bytes() == out.read_bytes(), ('snapshot', snapshot)
            elif not a.explore:
                raise AssertionError(('missing snapshot', snapshot))
            for label, mutant, required in mutations(code):
                check(stem + '-' + label, mutant, False, required)
    if not a.only:
        code = compile((HERE / 'k77/suspended/nested.py').read_bytes(), '<k77-budget>', 'exec', dont_inherit=True, optimize=0)
        pyc, out = a.work / 'budget-8.pyc', a.work / 'budget-8.py'
        write_pyc(pyc, code)
        proc = subprocess.run([str(a.driver), str(pyc), str(out), '8'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode == 1 and not proc.stdout and b'unit: resource limit reached' in proc.stderr, (proc.returncode, proc.stdout, proc.stderr)
        records.append(dict(case='budget-8', kind='resource refusal', failures=[]))
    counts = collections.Counter(r['kind'] for r in records)
    accepted = sum(1 for r in records if r['kind'] == 'single-fact edit' and r.get('outcome') == 'structured')
    (a.work / 'summary.json').write_text(json.dumps(dict(release='py3%d' % MINOR, cases=len(records), counts=counts,
                                                           accepted_edits=accepted, failures=bad, rows=records), indent=2) + '\n')
    print('py3%d K77 cases=%d %s accepted_edits=%d failures=%d' % (MINOR, len(records), dict(counts), accepted, len(bad)), flush=True)
    assert a.explore or not bad, bad[:3]


if __name__ == '__main__':
    main()

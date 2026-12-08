# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K83 controls and single-fact edits (CPython 3.6-3.8).

k83/async: the old asynchronous iteration protocol (SETUP_EXCEPT around
GET_ANEXT and its await, the StopAsyncIteration handler, the latch and the
five-instruction cleanup) in async for statements and async comprehensions.
k83/suspended (3.6-3.8): generators, coroutines and asynchronous generators
that suspend inside try/except statements only.

Every control must be recovered completely and verify strictly. Every edit
changes one fact of the compiled code object and must be refused or verify
strictly. A required edit must be refused by the proof at its subject code
object (the function, or the comprehension that holds the protocol): the
subject's outcome must not be structured, and the subject's reason is pinned
in k83/expected/py3X/reasons.json. Nothing here is imported or executed."""
import argparse, collections, json, opcode, subprocess, sys, types
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_k40_legacy import changed, child, with_child, decode, assemble, write_pyc, run, verdict
MINOR = sys.version_info[1]
HAS = opcode.opmap.__contains__
SETUPS = tuple(n for n in ('SETUP_EXCEPT', 'SETUP_FINALLY', 'SETUP_WITH') if HAS(n))
BLOCKS = SETUPS + tuple(n for n in ('SETUP_LOOP', 'POP_BLOCK', 'POP_EXCEPT', 'END_FINALLY') if HAS(n))
TESTS = ('POP_JUMP_IF_FALSE', 'POP_JUMP_IF_TRUE')
SUSPEND = ('YIELD_VALUE', 'YIELD_FROM')


def shifted(rows, at, extra):
    """Insert rows in front of index `at`; targets at or behind it move."""
    fresh = [x[:] for x in rows]
    for r in fresh:
        if r[2] is not None and r[2] >= at:
            r[2] += len(extra)
    fresh[at:at] = [list(x) for x in extra]
    return fresh


def removed(rows, at, count):
    """Delete rows[at:at+count]; no jump may name them, targets behind move."""
    fresh = [x[:] for x in rows]
    for r in fresh:
        if r[2] is not None:
            assert not at <= r[2] < at + count
            if r[2] >= at + count:
                r[2] -= count
    del fresh[at:at + count]
    return fresh


def subject(root):
    """(code object holding the protocol, function that puts an edited copy back, its name)."""
    f = child(root, 'f')
    for c in f.co_consts:
        if type(c) is types.CodeType and c.co_name.startswith('<') and 'GET_ANEXT' in [r[0] for r in decode(c)]:
            return c, (lambda edited, name=c.co_name: with_child(root, 'f', with_child(f, name, edited))), c.co_name
    return f, (lambda edited: with_child(root, 'f', edited)), 'f'


def protocol(c, rows):
    """Indices of the async-for protocol instructions (empty outside k83/async) and named roles."""
    rows_ = [r[0] for r in rows]
    found, roles = set(), collections.defaultdict(list)
    for a, name in enumerate(rows_):
        if name != 'GET_ANEXT':
            continue
        head = a - 1
        handler = rows[head][2]
        cleanup = rows[handler + 3][2]
        found |= {head, a, a + 1, a + 2, handler - 2, handler - 1} | set(range(handler, handler + 5)) | set(range(cleanup, cleanup + 5))
        roles['none'].append(a + 1)
        roles['await'].append(a + 2)
        roles['leave'].append(handler - 1)
        roles['body'].append(handler + 5)
        roles['end-finally'].append(handler + 4)
        roles['cleanup'].append(cleanup)
        if rows[cleanup - 1][0] == 'JUMP_ABSOLUTE' and rows[cleanup - 1][2] == head:
            found.add(cleanup - 1)
            roles['latch'].append(cleanup - 1)
        if cleanup + 5 < len(rows) and rows[cleanup + 5][0] == 'POP_BLOCK':
            found.add(cleanup + 5)
        if MINOR == 6 and rows_[a - 4] == 'GET_AITER':
            found |= {a - 4, a - 3, a - 2}
            roles['aiter-await'].append(a - 4)
            aiter = a - 4
        elif rows_[a - 2] == 'GET_AITER':
            found.add(a - 2)
            aiter = a - 2
        else:
            found.add(a - 2)
            roles['dot0'].append(a - 2)
            aiter = None
        if aiter is not None:
            for pc in range(aiter - 1, -1, -1):
                if rows_[pc] == 'SETUP_LOOP':
                    found.add(pc)
                    break
    return found, roles


def mutations(root, group):
    """(label, code, required refusal, subject name)."""
    c, put, name = subject(root)
    rows = decode(c)
    machinery, roles = protocol(c, rows) if group == 'async' else (set(), {})

    def edited(fresh, **more):
        return put(changed(c, co_code=assemble(fresh), **more))

    for i, row in enumerate(rows):
        edits = []
        mine = i in machinery
        if row[0] in BLOCKS:
            edits.append(('erased', 'NOP', 0, None, True))
        if row[0] in SETUPS:
            for other in SETUPS:
                if other != row[0]:
                    edits.append(('setup-' + other, other, row[1], row[2], True))
        if mine and row[0] not in BLOCKS:
            edits.append(('protocol-erased', 'NOP', 0, None, True))
        if row[2] is not None:
            for delta in (-1, 1):
                t = row[2] + delta
                forward = row[0] in ('JUMP_FORWARD', 'FOR_ITER') or row[0].startswith('SETUP_')
                if 0 <= t < len(rows) and (not forward or t > i):
                    edits.append(('target%+d' % delta, row[0], row[1], t, mine or row[0] == 'CONTINUE_LOOP' or row[0].startswith('SETUP_')))
        if row[0] in TESTS:
            edits.append(('test-sense', TESTS[row[0] == TESTS[0]], row[1], row[2], mine))
        if row[0] == 'JUMP_ABSOLUTE' and row[2] is not None and row[2] <= i:
            edits.append(('back-as-continue', 'CONTINUE_LOOP', row[1], row[2], mine))
        if i in roles.get('leave', ()):
            body = roles['body'][roles['leave'].index(i)]
            if row[0] == 'JUMP_ABSOLUTE':
                # The compiler threads a try-body jump that fits: the unthreaded spelling is not its output.
                edits.append(('unthreaded', 'JUMP_FORWARD', 0, body, True))
            elif rows[body][0] == 'JUMP_ABSOLUTE':
                # A jump that does not fit stays unthreaded: the threaded spelling is not its output.
                edits.append(('threaded-wide', 'JUMP_ABSOLUTE', 0, rows[body][2], True))
        if row[0] == 'GET_ANEXT':
            edits.append(('anext-as-aiter', 'GET_AITER', 0, None, True))
        if row[0] == 'GET_AITER':
            edits.append(('aiter-as-iter', 'GET_ITER', 0, None, True))
        if row[0] in SUSPEND:
            other = 'YIELD_FROM' if row[0] == 'YIELD_VALUE' else 'YIELD_VALUE'
            edits.append(('suspension-kind', other, 0, None, mine))
            edits.append(('suspension-erased', 'NOP' if row[0] == 'YIELD_VALUE' else 'POP_TOP', 0, None, mine))
        if row[0] in ('GET_AWAITABLE', 'GET_YIELD_FROM_ITER'):
            edits.append(('awaitable-erased', 'NOP', 0, None, False))
        if row[0] == 'COMPARE_OP' and row[1] == 10:
            edits.append(('match-operand', row[0], 2, None, True))
        if row[0] == 'DUP_TOP':
            edits.append(('dup-erased', 'NOP', 0, None, True))
        if row[0] == 'POP_TOP' and i and rows[i - 1][0] == 'POP_TOP':
            edits.append(('saved-exception', 'NOP', 0, None, True))
        if i in roles.get('end-finally', ()):
            edits.append(('end-finally-as-pop-except', 'POP_EXCEPT', 0, None, True))
            edits.append(('end-finally-as-pop-top', 'POP_TOP', 0, None, True))
        if i in roles.get('dot0', ()) and c.co_nlocals > 1:
            edits.append(('dot0-other-local', 'LOAD_FAST', 1, None, True))
        if row[0] == 'BREAK_LOOP':
            edits.append(('break-as-continue', 'CONTINUE_LOOP', 0, 0, False))
        if row[0] == 'RAISE_VARARGS' and i + 1 in roles.get('latch', ()):
            # Behind a return the 3.6/3.7 pass removes the latch unless a jump named it.
            edits.append(('latch-after-return', 'RETURN_VALUE', 0, None, True))
        for label, op, arg, target, required in edits:
            if not HAS(op):
                continue
            fresh = [x[:] for x in rows]
            fresh[i] = [op, arg, target]
            try:
                code = edited(fresh)
            except AssertionError:
                continue
            yield '%03d-%s' % (i, label), code, required, name
    for i, row in enumerate(rows):
        # One block close more in front of a suspension or a back edge.
        if row[0] in ('YIELD_VALUE', 'YIELD_FROM', 'BREAK_LOOP') or (row[0] == 'JUMP_ABSOLUTE' and row[2] is not None and row[2] <= i):
            for op in ('POP_BLOCK', 'POP_EXCEPT'):
                yield '%03d-extra-%s' % (i, op), edited(shifted(rows, i, [[op, 0, None]])), True, name
    # The await's None is the compiler's one None constant.
    for i in list(roles.get('none', [])) + [a + 1 for a in roles.get('aiter-await', [])]:
        for label, value in (('none-second', None), ('none-other', 'k83')):
            fresh = [x[:] for x in rows]
            fresh[i][1] = len(c.co_consts)
            yield '%03d-%s' % (i, label), edited(fresh, co_consts=c.co_consts + (value,)), True, name
    # 3.6 awaits the asynchronous iterator of an async for statement.
    for i in roles.get('aiter-await', ()):
        for delta in (0, -1, -2):
            yield '%03d-aiter-unawaited-stack%+d' % (i, delta), edited(removed(rows, i + 1, 2), co_stacksize=c.co_stacksize + delta), True, name
    if 'StopAsyncIteration' in c.co_names:
        # The handler must name the exhaustion exception of asynchronous iteration.
        names = tuple('StopIteration' if n == 'StopAsyncIteration' else n for n in c.co_names)
        yield 'handler-name', put(changed(c, co_names=names)), True, name
    for delta in (-1, 1):
        yield 'stack%+d' % delta, put(changed(c, co_stacksize=c.co_stacksize + delta)), True, name
    for flag in (0x20, 0x80, 0x100, 0x200):
        yield 'flag%x' % flag, put(changed(c, co_flags=c.co_flags ^ flag)), True, name
    yield 'unused-constant', put(changed(c, co_consts=c.co_consts + (9137,))), True, name
    if name != 'f' and MINOR == 6:
        # The 3.6 call site awaits the asynchronous iterator it passes to the comprehension.
        f = child(root, 'f')
        frows = decode(f)
        for i, row in enumerate(frows):
            if row[0] == 'GET_AITER':
                for delta in (0, -1, -2):
                    yield ('call-%03d-aiter-unawaited-stack%+d' % (i, delta),
                           with_child(root, 'f', changed(f, co_code=assemble(removed(frows, i + 1, 2)), co_stacksize=f.co_stacksize + delta)),
                           True, 'f')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--explore', action='store_true')
    p.add_argument('--only')
    a = p.parse_args()
    assert MINOR in (6, 7, 8), 'K83 covers CPython 3.6-3.8'
    a.work.mkdir(parents=True, exist_ok=True)
    expected = HERE / 'k83/expected' / ('py3%d' % MINOR)
    if a.update_snapshots:
        expected.mkdir(parents=True, exist_ok=True)
    pinned_file = expected / 'reasons.json'
    pinned = json.loads(pinned_file.read_text()) if pinned_file.exists() else {}
    records, bad, reasons = [], [], {}

    def check(name, code, positive, required=False, target='f'):
        pyc, out = a.work / (name + '.pyc'), a.work / (name + '.py')
        write_pyc(pyc, code)
        u = run(a.driver, pyc, out)
        v = verdict(code, u, out)
        hits = [x for x in u['code_objects'] if x['qualified_name'].split('.')[-1] == target]
        failures = []
        if len(hits) != 1:
            failures.append('subject %s not reported once' % target)
            hits = [dict(outcome='missing', reason='')]
        s = hits[0]
        if v['status'] not in ('verified', 'incomplete') or any(x['status'] == 'mismatch' for x in v['code_objects']):
            failures.append('strict mismatch or compilation failure')
        if positive and (not u['complete'] or v['status'] != 'verified'):
            failures.append('control not complete')
        if required:
            if s['outcome'] == 'structured':
                failures.append('required refusal accepted by the proof at ' + target)
            elif not s.get('reason') or 'limit' in s['reason']:
                failures.append('required refusal without a proof reason at ' + target)
            reasons[name] = s.get('reason', '')
            if not a.update_snapshots and pinned.get(name) != s.get('reason', ''):
                failures.append('reason %r differs from the pinned %r' % (s.get('reason', ''), pinned.get(name)))
        records.append(dict(case=name, kind='control' if positive else 'required refusal' if required else 'single-fact edit',
                            subject=target, outcome=s['outcome'], reason=s.get('reason', ''), status=v['status'], failures=failures))
        if failures:
            bad.append(dict(case=name, failures=failures, unit=u, comparison=v))
            print('BAD', name, failures, s.get('reason', ''), flush=True)
        if positive and not failures:
            report = a.work / (name + '.unit.json')
            report.write_text(json.dumps(u))
            cli = subprocess.run([sys.executable, '-I', '-B', str(HERE / 'compare_code.py'), '--original', str(pyc), '--source', str(out),
                                  '--unit-report', str(report), '--json'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60,
                                 creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            assert not cli.returncode, (name, cli.stdout, cli.stderr)
        return out

    for group in (('async', 'suspended') if MINOR <= 7 else ('suspended',)):
        for fixture in sorted((HERE / 'k83' / group).glob('*.py')):
            if a.only and a.only not in fixture.stem:
                continue
            text = fixture.read_bytes()
            if b'# k83-releases:' in text and ('3%d' % MINOR).encode() not in text.split(b'# k83-releases:', 1)[1].split(b'(', 1)[0]:
                continue
            code = compile(text, fixture.name, 'exec', dont_inherit=True, optimize=0)
            c, _, _ = subject(code)
            names = [row[0] for row in decode(c)]
            if group == 'async':
                assert 'GET_ANEXT' in names, fixture
            else:
                assert SETUPS[0] in names and 'SETUP_WITH' not in names, fixture
                assert c.co_flags & (0x20 | 0x80 | 0x200), fixture
            stem = group + '-' + fixture.stem
            out = check(stem, code, True)
            snapshot = expected / (group + '-' + fixture.name)
            if a.update_snapshots:
                snapshot.write_bytes(out.read_bytes())
            if snapshot.exists():
                assert snapshot.read_bytes() == out.read_bytes(), ('snapshot', snapshot)
            elif not a.explore:
                raise AssertionError(('missing snapshot', snapshot))
            for label, mutant, required, target in mutations(code, group):
                check(stem + '-' + label, mutant, False, required, target)
    if a.update_snapshots and not a.only:
        pinned_file.write_text(json.dumps(reasons, indent=1, sort_keys=True) + '\n')
    elif not a.only:
        missing = sorted(set(pinned) - set(reasons))
        if missing:
            bad.append(dict(case='pinned reasons', failures=['pinned case not produced: %s' % missing[:5]]))
    counts = collections.Counter(r['kind'] for r in records)
    accepted = [r for r in records if r['kind'] == 'single-fact edit' and r['outcome'] == 'structured']
    (a.work / 'summary.json').write_text(json.dumps(dict(release='py3%d' % MINOR, cases=len(records), counts=counts,
                                                           accepted_edits=len(accepted),
                                                           accepted_verified=sum(1 for r in accepted if r['status'] == 'verified'),
                                                           failures=bad, rows=records), indent=2, default=str) + '\n')
    print('py3%d K83 cases=%d %s accepted_edits=%d (verified %d) failures=%d' % (
        MINOR, len(records), dict(counts), len(accepted), sum(1 for r in accepted if r['status'] == 'verified'), len(bad)), flush=True)
    assert a.explore or not bad, [(b['case'], b['failures']) for b in bad[:5]]


if __name__ == '__main__':
    main()

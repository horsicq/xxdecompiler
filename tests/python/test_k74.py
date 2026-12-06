# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K74 controls and single-fact edits: 3.6/3.7 loop exits that
unwind protected blocks (BREAK_LOOP, CONTINUE_LOOP) and protected bodies whose
POP_BLOCK the peephole pass removed. Nothing here is imported or executed."""
import argparse, collections, json, opcode, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_k40_legacy import changed, child, with_child, decode, assemble, write_pyc, run, verdict, entry
MINOR = sys.version_info[1]
SETUPS = ('SETUP_EXCEPT', 'SETUP_FINALLY', 'SETUP_WITH')
BLOCKS = SETUPS + ('SETUP_LOOP', 'POP_BLOCK', 'POP_EXCEPT', 'END_FINALLY', 'WITH_CLEANUP_START', 'WITH_CLEANUP_FINISH')


WIDTH = '''def f(self, i, decode, a, b, c, d, rows):
    if self.m():
        if decode:
            return None
        if i is None:
            return self.p
        else:
            return self.p[i]
%s
    for row in rows:
        try:
            if skip(row):
                continue
            if b:
                c = a.encode('ascii', 'se')
                if not decode:
                    try:
                        d = c.decode(self.g('charset', 'ascii'), 'replace')
                    except LookupError:
                        d = c.decode('ascii', 'replace')
            elif decode:
                c = a
        except KeyError:
            pass
    return d
'''


def width_source(pad):
    """Padding of 10-byte and 4-byte statements moves the inner try exit across the one-byte address boundary."""
    lines = ['    a = b.x%d(c)' % k for k in range(pad // 3)] + ['    a = b'] * (pad % 3)
    return WIDTH % '\n'.join(lines or ['    pass'])


def loops(rows):
    """Lexical (setup, pop) pairs of SETUP_LOOP blocks, by the static pairing of a compiler body."""
    stack, pairs = [], {}
    for i, row in enumerate(rows):
        while stack and rows[stack[-1]][0] != 'SETUP_LOOP' and rows[stack[-1]][2] <= i:
            stack.pop()
        if row[0] in SETUPS + ('SETUP_LOOP',):
            stack.append(i)
        elif row[0] == 'POP_BLOCK' and stack:
            top = stack.pop()
            if rows[top][0] == 'SETUP_LOOP':
                pairs[top] = i
    return pairs


def loop_of(rows, pairs, i):
    inside = [s for s, p in pairs.items() if s < i < p]
    return max(inside) if inside else None


def mutations(root):
    """(label, code, required refusal). Every other accepted edit must verify strictly."""
    c = child(root, 'f')
    rows = decode(c)
    pairs = loops(rows)
    for i, row in enumerate(rows):
        edits = []
        loop = loop_of(rows, pairs, i)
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
                    # A CONTINUE_LOOP has exactly one target: the header of its own loop.
                    edits.append(('target%+d' % delta, row[0], row[1], t, row[0] == 'CONTINUE_LOOP'))
        if row[0] == 'CONTINUE_LOOP':
            # The same transfer without the unwind leaves the crossed blocks open.
            edits.append(('continue-as-jump', 'JUMP_ABSOLUTE', row[1], row[2], True))
            edits.append(('continue-as-break', 'BREAK_LOOP', 0, None, False))
            edits.append(('continue-to-setup', 'CONTINUE_LOOP', row[1], loop, True))
            for other in pairs:
                if other != loop:
                    edits.append(('continue-other-loop', 'CONTINUE_LOOP', row[1], other + 1, True))
        if row[0] == 'BREAK_LOOP' and loop is not None:
            exit_ = rows[loop][2]
            edits.append(('break-as-jump', 'JUMP_ABSOLUTE', 0, exit_, True))
            edits.append(('break-as-forward', 'JUMP_FORWARD', 0, exit_, True))
            edits.append(('break-to-pop', 'JUMP_ABSOLUTE', 0, pairs[loop], True))
            header = next((j for j in range(loop + 1, pairs[loop]) if rows[j][0] == 'FOR_ITER' and rows[j][2] == pairs[loop]), loop + 1)
            edits.append(('break-as-continue', 'CONTINUE_LOOP', 0, header, False))
        if row[0] == 'RETURN_VALUE' and i + 1 < len(rows) and any(r[0] in SETUPS and r[2] == i + 1 for r in rows):
            # The handler follows directly: the body's POP_BLOCK was removed behind this return.
            edits.append(('return-as-pop', 'POP_TOP', 0, None, True))
            edits.append(('return-as-raise', 'RAISE_VARARGS', 1, None, True))
        if row[0] == 'JUMP_ABSOLUTE' and row[2] is not None and row[2] <= i and loop is not None:
            edits.append(('latch-as-continue', 'CONTINUE_LOOP', row[1], row[2], False))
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
        # One protected block more or less between an exit and its loop.
        if row[0] in ('BREAK_LOOP', 'CONTINUE_LOOP'):
            for j in range(i - 1, -1, -1):
                if rows[j][0] == 'POP_BLOCK' or rows[j][0] in SETUPS:
                    break
            for name in ('POP_BLOCK', 'POP_EXCEPT'):
                fresh = [x[:] for x in rows]
                fresh.insert(i, [name, 0, None])
                for r in fresh:
                    if r[2] is not None and r[2] > i:
                        r[2] += 1
                yield '%03d-extra-%s' % (i, name), with_child(root, 'f', changed(c, co_code=assemble(fresh))), True
    setups = [r[2] for r in rows if r[0] in SETUPS]
    for i, row in enumerate(rows):
        # Review 1.2: a POP_BLOCK in front of the return that ends a protected body.
        if row[0] == 'RETURN_VALUE' and i + 1 in setups:
            fresh = [x[:] for x in rows]
            fresh.insert(i, ['POP_BLOCK', 0, None])
            for r in fresh:
                if r[2] is not None and r[2] >= i:
                    r[2] += 1
            yield '%03d-pop-before-return' % i, with_child(root, 'f', changed(c, co_code=assemble(fresh))), True
        # Review 1.1: the handler exit in front of the statement's own POP_TOP.
        if row[0] == 'POP_EXCEPT' and i >= 2 and rows[i - 1][0] == 'POP_TOP' and rows[i - 2][0] == 'CALL_FUNCTION':
            fresh = [x[:] for x in rows]
            fresh[i - 1], fresh[i] = fresh[i], fresh[i - 1]
            yield '%03d-pop-except-early' % i, with_child(root, 'f', changed(c, co_code=assemble(fresh))), True
        # Review 1.3: a threaded jump put back on the unconditional jump it was threaded through.
        if row[0] in ('JUMP_ABSOLUTE', 'JUMP_FORWARD') and row[2] is not None and row[2] > i:
            for j in range(i + 1, len(rows)):
                if rows[j][0] in ('JUMP_FORWARD', 'JUMP_ABSOLUTE') and rows[j][2] == row[2]:
                    fresh = [x[:] for x in rows]
                    fresh[i] = ['JUMP_FORWARD', 0, j]
                    yield '%03d-unthreaded-%03d' % (i, j), with_child(root, 'f', changed(c, co_code=assemble(fresh))), True
                    break
    for delta in (-1, 1):
        yield 'stack%+d' % delta, with_child(root, 'f', changed(c, co_stacksize=c.co_stacksize + delta)), True
    for flag in (1, 2, 0x20, 0x200):
        yield 'flag%x' % flag, with_child(root, 'f', changed(c, co_flags=c.co_flags ^ flag)), True
    yield 'unused-constant', with_child(root, 'f', changed(c, co_consts=c.co_consts + (9137,))), True


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--explore', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    expected = HERE / 'k74/expected' / ('py3%d' % MINOR)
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

    for fixture in sorted((HERE / 'k74/sources').glob('*.py')):
        code = compile(fixture.read_bytes(), fixture.name, 'exec', dont_inherit=True, optimize=0)
        names = [row[0] for row in decode(child(code, 'f'))]
        assert 'SETUP_LOOP' in names and any(n in names for n in SETUPS), fixture
        out = check(fixture.stem, code, True)
        snapshot = expected / fixture.name
        if a.update_snapshots:
            snapshot.write_bytes(out.read_bytes())
        if snapshot.exists():
            assert snapshot.read_bytes() == out.read_bytes(), ('snapshot', snapshot)
        elif not a.explore:
            raise AssertionError(('missing snapshot', snapshot))
        for label, mutant, required in mutations(code):
            check(fixture.stem + '-' + label, mutant, False, required)
    # Shapes the replay does not cover must stay fallbacks: an exit out of a bound handler, a break in a finally suite.
    for fixture in sorted((HERE / 'k74/refused').glob('*.py')):
        code = compile(fixture.read_bytes(), fixture.name, 'exec', dont_inherit=True, optimize=0)
        check('refused-' + fixture.stem, code, False, True)
    # Width history: an `else` behind a `return` decides an EXTENDED_ARG, and with it whether a jump was threaded.
    hits = 0
    for pad in range(0, 60):
        code = compile(width_source(pad), '<k74-width>', 'exec', dont_inherit=True, optimize=0)
        rows = decode(child(code, 'f'))
        offsets, at = [], 0
        for r in rows:
            arg, prefix = r[1], 0
            while arg >> (8 * (prefix + 1)):
                prefix += 1
            offsets.append(at + 2 * prefix)
            at += 2 * prefix + 2
        near = any(r[0] in ('JUMP_FORWARD', 'JUMP_ABSOLUTE') and r[2] is not None and rows[r[2]][0] in ('JUMP_FORWARD', 'JUMP_ABSOLUTE')
                   and 255 < offsets[rows[r[2]][2]] - 2 * (rows[rows[r[2]][2]][1] > 255) <= 300 for r in rows)
        if not near:
            continue
        check('width-%02d' % pad, code, False)
        hits += 'unthreaded jump width' in records[-1].get('reason', '')
    assert hits or a.explore, 'no width-history refusal was exercised'
    code = compile((HERE / 'k74/sources/nested_blocks.py').read_bytes(), '<k74-budget>', 'exec', dont_inherit=True, optimize=0)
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
    print('py3%d K74 cases=%d %s accepted_edits=%d failures=%d' % (MINOR, len(records), dict(counts), accepted, len(bad)), flush=True)
    assert a.explore or not bad, bad[:3]


if __name__ == '__main__':
    main()

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only legacy typed-handler else ownership and one-fact refusals."""
import argparse, json, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_k40_legacy import changed, child, with_child, decode, assemble, write_pyc, run, verdict, entry
MINOR = sys.version_info[1]


def mutations(root):
    c = child(root, 'f')
    rows = decode(c)
    dispatch = next(p[2] for p in rows if p[0] in ('SETUP_EXCEPT', 'SETUP_FINALLY'))
    normal = dispatch - 1
    first = rows[normal][2]
    restore = next(i for i, p in enumerate(rows[:-1]) if p[0] == 'POP_EXCEPT' and rows[i+1][0] == 'JUMP_FORWARD')
    handler = restore + 1
    match = next(i for i, p in enumerate(rows) if p[0] in ('POP_JUMP_IF_FALSE', 'JUMP_IF_NOT_EXC_MATCH'))
    cleanup = first - 1
    edits = [('normal-jump-kind', normal, 'JUMP_ABSOLUTE', None, rows[normal][2]),
             ('handler-jump-kind', handler, 'JUMP_ABSOLUTE', None, rows[handler][2]),
             ('handler-join-before', handler, None, None, rows[handler][2]-1),
             ('handler-join-after', handler, None, None, rows[handler][2]+1),
             ('normal-foreign-entry', normal, None, None, first+1),
             ('normal-handler-entry', normal, None, None, dispatch+1),
             ('restore-nop', restore, 'NOP', 0, None),
             ('cleanup-nop', cleanup, 'NOP', 0, None),
             ('header-pop', match+1, 'NOP', 0, None),
             ('match-target', match, None, None, rows[match][2]-1)]
    if MINOR < 9:
        edits.append(('match-operand', match-1, None, 2, None))
    else:
        edits.extend([('match-kind', match, 'POP_JUMP_IF_FALSE', None, rows[match][2]),
                      ('reraise-operand', cleanup, None, 1, None)])
    for i, row in enumerate(rows):
        if row[0] == 'ROT_FOUR': edits.append(('return-rotation-%d'%i, i, 'ROT_THREE', 0, None))
        if row[0] == 'LOAD_CONST' and i > 0 and rows[i-1][0] == 'POP_EXCEPT' and rows[i+1][0] == 'RETURN_VALUE':
            edits.append(('literal-return-load-%d'%i, i, 'LOAD_FAST', 0, None))
        if row[0] in ('SETUP_EXCEPT', 'SETUP_FINALLY'):
            edits.append(('setup-target-%d'%i, i, None, None, row[2]+1))
        if row[0] == 'JUMP_FORWARD' and i != normal and i != handler:
            edits.append(('other-jump-kind-%d'%i, i, 'JUMP_ABSOLUTE', None, row[2]))
    for label, at, name, arg, target in edits:
        fresh = [p[:] for p in rows]
        if name is not None: fresh[at][0] = name
        if arg is not None: fresh[at][1] = arg
        if target is not None: fresh[at][2] = target
        elif name == 'NOP': fresh[at][2] = None
        body = changed(c, co_code=assemble(fresh))
        assert len(body.co_code) == len(c.co_code), label
        assert body.co_lnotab == c.co_lnotab
        yield label, with_child(root, 'f', body)
    for delta in (-1, 1):
        yield 'stack-%+d'%delta, with_child(root, 'f', changed(c, co_stacksize=c.co_stacksize+delta))
    for flag in (1, 2, 0x20, 0x80, 0x200):
        yield 'flags-%x'%flag, with_child(root, 'f', changed(c, co_flags=c.co_flags^flag))
    yield 'unused-constant', with_child(root, 'f', changed(c, co_consts=c.co_consts+(9137,)))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    expected = HERE/'k64/expected'/('py3%d'%MINOR)
    if a.update_snapshots: expected.mkdir(parents=True, exist_ok=True)
    records = []
    def check(label, code, positive):
        pyc = a.work/(label+'.pyc'); out = a.work/(label+'.py')
        write_pyc(pyc, code)
        u = run(a.driver, pyc, out); v = verdict(code, u, out)
        (a.work/(label+'.unit.json')).write_text(json.dumps(u, indent=2)+'\n')
        assert v['status'] in ('verified', 'incomplete'), (label, u, v)
        assert not any(o['status'] == 'mismatch' for o in v['code_objects']), (label, u, v)
        if positive:
            assert u['complete'] and v['status'] == 'verified', (label, u, v)
            cli = subprocess.run([sys.executable, '-I', '-B', str(HERE/'compare_code.py'),
                '--original', str(pyc), '--source', str(out), '--unit-report', str(a.work/(label+'.unit.json')), '--json'],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0), timeout=60)
            assert cli.returncode == 0, (label, cli.stdout, cli.stderr)
        else:
            assert entry(u, 'f')['outcome'] == 'fallback' and entry(u, 'f')['reason'], (label, u, v)
        kind = 'compiler control' if positive else 'boundary refusal' if label.startswith('headers-') else 'one-fact refusal'
        records.append(dict(case=label, kind=kind, unit=u, comparison=v))
        return out
    for fixture in sorted((HERE/'k64/sources').glob('*.py')):
        code = compile(fixture.read_bytes(), fixture.name, 'exec', dont_inherit=True, optimize=0)
        out = check(fixture.stem, code, True)
        snapshot = expected/fixture.name
        if a.update_snapshots: snapshot.write_bytes(out.read_bytes())
        assert snapshot.read_bytes() == out.read_bytes(), ('snapshot', snapshot)
        for label, mutant in mutations(code): check(fixture.stem+'-'+label, mutant, False)
    for count in (63, 64):
        source = 'def f(fetch, handle, flag):\n    try:\n        fetch()\n'
        source += ''.join('    except ValueError:\n        handle(%d)\n'%i for i in range(count))
        source += '    else:\n        if flag:\n            handle(701)\n    handle(702)\n'
        code = compile(source, '<bounded-headers>', 'exec', dont_inherit=True, optimize=0)
        check('headers-%d'%count, code, count == 63)
    code = compile((HERE/'k64/sources/typed_else_branch.py').read_bytes(), '<budget>', 'exec', dont_inherit=True, optimize=0)
    pyc = a.work/'budget.pyc'; out = a.work/'budget.py'; write_pyc(pyc, code)
    proc = subprocess.run([str(a.driver), str(pyc), str(out), '8'], stdout=subprocess.PIPE,
        stderr=subprocess.PIPE, timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    assert proc.returncode == 1 and not proc.stdout and b'unit: resource limit reached' in proc.stderr, (proc.returncode, proc.stdout, proc.stderr)
    records.append(dict(case='budget-8', kind='resource refusal', exit=proc.returncode, diagnostic=proc.stderr.decode('utf-8')))
    (a.work/'summary.json').write_text(json.dumps(dict(release='py3%d'%MINOR, cases=records), indent=2)+'\n')
    print('py3%d %d/%d compile-only K64 cases'%(MINOR, len(records), len(records)))
if __name__ == '__main__': main()

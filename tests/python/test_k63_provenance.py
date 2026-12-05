# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K63: provenance of the unreachable compiler epilogues of 3.6-3.9. Compile only.

Every fixture under k63/sources is an original probe whose function f ends a suite with a
statement that cannot fall through. The matching compiler leaves the suite epilogue behind it
(inaccessible instructions); the fixture must be recovered completely and pass the strict
comparator. Then every inaccessible instruction of f is changed in exactly one fact the proof
checks (opcode, operand, jump spelling, jump target, line marker, presence, repetition). CPython
cannot emit those code objects: each must be refused with a named reason, and no structured
object of the unit may compare as a mismatch. Two edits may keep a structured answer when it
compares exactly: removing an epilogue instruction can describe a different valid program, and
a line marker on an instruction that an older proof owns is outside the comparator. Nothing is
executed or imported.
"""
import argparse
import dis
import json
import opcode
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_k40_legacy import changed, child, with_child, decode, assemble, write_pyc, run, verdict, entry
MINOR = sys.version_info[1]
STOP = ('RETURN_VALUE', 'RAISE_VARARGS', 'JUMP_FORWARD', 'JUMP_ABSOLUTE', 'BREAK_LOOP', 'CONTINUE_LOOP', 'RERAISE')
SWAP = {'POP_EXCEPT': 'POP_BLOCK', 'POP_BLOCK': 'POP_EXCEPT', 'JUMP_FORWARD': 'JUMP_ABSOLUTE', 'JUMP_ABSOLUTE': 'JUMP_FORWARD',
        'RETURN_VALUE': 'POP_TOP', 'END_FINALLY': 'POP_TOP', 'RERAISE': 'POP_TOP', 'BEGIN_FINALLY': 'DUP_TOP', 'DUP_TOP': 'POP_TOP',
        'POP_TOP': 'DUP_TOP', 'LOAD_CONST': 'LOAD_FAST', 'STORE_FAST': 'STORE_GLOBAL', 'DELETE_FAST': 'DELETE_GLOBAL',
        'CALL_FUNCTION': 'BUILD_TUPLE'}


def unreachable(rows):
    """Indexes of the instructions no path from the entry reaches (handler entries are jump targets)."""
    seen, work = set(), [0]
    while work:
        at = work.pop()
        if at in seen or at >= len(rows):
            continue
        seen.add(at)
        name, _, target = rows[at]
        if target is not None:
            work.append(target)
        if name not in STOP:
            work.append(at + 1)
    return [at for at in range(len(rows)) if at not in seen]


def line_table(code, rows, extra):
    """co_lnotab of the original line starts plus one more line start at instruction `extra`."""
    offsets, at = [], 0
    for _, arg, _ in rows:
        offsets.append(at)
        at += 2 + 2 * sum(1 for shift in (8, 16, 24) if arg >> shift)
    starts = dict(dis.findlinestarts(code))
    line = max(starts.values()) + 1
    starts[offsets[extra]] = line
    out, address, current = bytearray(), 0, code.co_firstlineno
    for offset in sorted(starts):
        step, delta = offset - address, starts[offset] - current
        while step > 254:
            out += bytes((254, 0))
            step -= 254
        while delta > 127:
            out += bytes((step, 127))
            step, delta = 0, delta - 127
        while delta < -128:
            out += bytes((step, 128))
            step, delta = 0, delta + 128
        out += bytes((step, delta & 255))
        address, current = offset, starts[offset]
    return bytes(out)


def mutations(root):
    """(kind, mutated module code, must be refused) for every inaccessible instruction of f."""
    code = child(root, 'f')
    base = decode(code)
    assert assemble(base) == code.co_code, 'fixture uses a jump prefix the assembler does not reproduce'
    dead = unreachable(base)
    assert dead, 'fixture has no inaccessible instruction'

    def emit(kind, rows, refused=True, **fields):
        return kind, with_child(root, 'f', changed(code, co_code=assemble(rows), **fields)), refused

    for at in dead:
        name, arg, target = base[at]
        tag = '%d-%s' % (at, name)
        rows = [row[:] for row in base]
        rows[at][0] = SWAP[name]
        if name in ('JUMP_FORWARD', 'JUMP_ABSOLUTE') and name == 'JUMP_ABSOLUTE' and target <= at:
            rows[at] = ['POP_JUMP_IF_FALSE', arg, target]
        elif name == 'LOAD_CONST':
            rows[at][1] = 0
        yield emit(tag + '-opcode', rows)
        rows = [row[:] for row in base]
        rows[at] = ['NOP', 0, None]
        yield emit(tag + '-nop', rows)
        if target is not None:
            for step in (1, -1):
                if 0 <= target + step < len(base) and target + step != at:
                    rows = [row[:] for row in base]
                    rows[at][2] = target + step
                    yield emit(tag + ('-target-next' if step > 0 else '-target-previous'), rows)
        elif name == 'LOAD_CONST':
            other = next((i for i, value in enumerate(code.co_consts) if value is not None and i != arg), None)
            if other is not None:
                rows = [row[:] for row in base]
                rows[at][1] = other
                yield emit(tag + '-operand', rows)
        elif name in ('STORE_FAST', 'DELETE_FAST') and code.co_nlocals > 1:
            rows = [row[:] for row in base]
            rows[at][1] = (arg + 1) % code.co_nlocals
            yield emit(tag + '-operand', rows)
        elif name == 'CALL_FUNCTION':
            rows = [row[:] for row in base]
            rows[at][1] = arg + 1
            yield emit(tag + '-operand', rows)
        # The comparator does not read line tables: an older proof that owns this instruction may keep its answer.
        yield emit(tag + '-line', [row[:] for row in base], False, co_lnotab=line_table(code, base, at))
        # One more copy of the instruction, and the instruction left out.
        rows = [row[:] for row in base]
        rows.insert(at, base[at][:])
        for row in rows:
            if row[2] is not None and row[2] > at:
                row[2] += 1
        yield emit(tag + '-repeated', rows)
        rows = [row[:] for row in base[:at] + base[at + 1:]]
        usable = True
        for row in rows:
            if row[2] is not None:
                usable = usable and row[2] != at
                row[2] -= row[2] > at
        # Without any inaccessible instruction left the code object is outside this proof (see k63/README.md).
        if usable and len(dead) > 1:
            yield emit(tag + '-missing', rows, False)
    # Facts of the whole code object the proof depends on.
    at = dead[0]
    rows = [row[:] for row in base]
    rows.insert(at, ['EXTENDED_ARG', 0, None])
    for row in rows:
        if row[2] is not None and row[2] > at:
            row[2] += 1
    # The comparator folds prefixes into their instruction; the K63 proof refuses the history they record.
    yield emit('prefix-not-minimal', rows, False)
    yield 'stack-high', with_child(root, 'f', changed(code, co_stacksize=code.co_stacksize + 1)), True
    yield 'unused-constant', with_child(root, 'f', changed(code, co_consts=code.co_consts + (99991,))), True


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    expected = HERE / 'k63/expected' / ('py3%d' % MINOR)
    if a.update_snapshots:
        expected.mkdir(parents=True, exist_ok=True)
    records, counts = [], dict(controls=0, refused=0, other_program=0, line_refused=0)
    releases = json.loads((HERE / 'k63/releases.json').read_text())

    def check(name, code, kind, positive, refused):
        pyc, output = a.work / (name + '.pyc'), a.work / (name + '.py')
        write_pyc(pyc, code)
        unit = run(a.driver.resolve(), pyc, output)
        comparison = verdict(code, unit, output)
        target = entry(unit, 'f')
        records.append(dict(case=name, kind=kind, outcome=target['outcome'], reason=target['reason'], status=comparison['status']))
        assert comparison['status'] in ('verified', 'incomplete'), (name, unit, comparison)
        assert not any(x['status'] == 'mismatch' for x in comparison['code_objects']), (name, unit, comparison)
        if positive:
            assert unit['complete'] and comparison['status'] == 'verified', (name, unit, comparison)
            report = a.work / (name + '.unit.json')
            report.write_text(json.dumps(unit))
            proc = subprocess.run([sys.executable, '-I', '-B', str(HERE / 'compare_code.py'), '--original', str(pyc), '--source', str(output),
                                   '--unit-report', str(report), '--json'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120,
                                  creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            assert proc.returncode == 0, (name, proc.stdout, proc.stderr)
            counts['controls'] += 1
        elif target['outcome'] == 'fallback':
            assert target['reason'], (name, unit)
            counts['refused'] += 1
            counts['line_refused'] += name.endswith('-line')
        else:
            # A structured answer is acceptable only where the edit can be another program, and only when it compares exactly.
            assert not refused and comparison['status'] == 'verified', (name, unit, comparison)
            counts['other_program'] += 1
        return output

    first = None
    for source in sorted((HERE / 'k63/sources').glob('*.py')):
        if MINOR not in releases.get(source.stem, [6, 7, 8, 9]):
            continue
        code = compile(source.read_bytes(), source.name, 'exec', dont_inherit=True, optimize=0)
        first = first or code
        output = check(source.stem, code, 'compiler control', True, False)
        snapshot = expected / source.name
        if a.update_snapshots:
            snapshot.write_bytes(output.read_bytes())
        assert snapshot.read_bytes() == output.read_bytes(), ('snapshot', source)
        for kind, mutant, refused in mutations(code):
            check(source.stem + '-' + kind, mutant, 'one-fact bytecode edit', False, refused)
    pyc, output = a.work / 'budget.pyc', a.work / 'budget.py'
    write_pyc(pyc, first)
    proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(output), '8'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    assert proc.returncode == 1 and not proc.stdout and b'unit: resource limit reached' in proc.stderr, (proc.returncode, proc.stdout, proc.stderr)
    records.append(dict(case='budget-8', kind='resource refusal', exit=proc.returncode, diagnostic=proc.stderr.decode('utf-8')))
    (a.work / 'summary.json').write_text(json.dumps(dict(release='py3%d' % MINOR, counts=counts, cases=records), indent=1) + '\n')
    assert counts['controls'] and counts['refused'], counts
    print('py3%d %d compile-only K63 cases: %d compiler controls, %d one-fact refusals (%d of them line markers), '
          '%d edits with an exact structured answer, 1 resource refusal'
          % (MINOR, len(records), counts['controls'], counts['refused'], counts['line_refused'], counts['other_program']))


if __name__ == '__main__':
    main()

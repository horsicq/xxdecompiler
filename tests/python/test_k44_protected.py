# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only legacy protected fixtures and hand-built refusal witnesses."""
import argparse
import json
import dis
import opcode
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_k40_legacy import changed, child, with_child, decode, recode, write_pyc, run, verdict, entry

MINOR = sys.version_info[1]


def mutated(code, name):
    function = child(code, 'f')
    rows = decode(function)
    if name == 'dead-pop-except':
        at = next(i for i, row in enumerate(rows) if row[0] == 'POP_EXCEPT')
        rows[at] = ['POP_TOP', 0, None]
    elif name == 'dead-pop-block':
        at = next(i for i, row in enumerate(rows) if row[0] == 'POP_BLOCK')
        rows[at] = ['POP_EXCEPT', 0, None]
    elif name == 'foreign-epilogue-entry':
        at = next(i for i, row in enumerate(rows) if row[0] == 'POP_EXCEPT')
        jump = next(i for i, row in enumerate(rows) if row[0] == 'JUMP_FORWARD')
        rows[jump][2] = at
    elif name == 'different-loop-header':
        jumps = [i for i, row in enumerate(rows) if row[0] == 'JUMP_ABSOLUTE']
        rows[jumps[-1]][2] += 1
    elif name == 'changed-next-header':
        branch = next(i for i, row in enumerate(rows)
                      if row[0] in ('POP_JUMP_IF_FALSE', 'JUMP_IF_NOT_EXC_MATCH'))
        rows[branch][2] -= 1
    elif name == 'protected-join-entry':
        jump = next(i for i, row in enumerate(rows) if row[0] == 'JUMP_FORWARD')
        setup = next(row for row in rows if row[0] in ('SETUP_EXCEPT', 'SETUP_FINALLY'))
        rows[jump][2] = setup[2]
    elif name == 'stacksize':
        return with_child(code, 'f', changed(function, co_stacksize=function.co_stacksize + 1))
    elif name == 'nested-handler-tuple-stacksize':
        nested = child(mutated(code, 'nested-handler-tuple'), 'f')
        return with_child(code, 'f', changed(nested, co_stacksize=nested.co_stacksize + 1))
    elif name == 'nested-handler-tuple':
        values = list(function.co_consts)
        at = next(i for i, value in enumerate(values) if value == (11, 22, 33))
        values[at] = ((11,), 22, 33)
        return with_child(code, 'f', changed(function, co_consts=tuple(values)))
    elif name == 'value-keeping-latch':
        at = next(i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE')
        rows[at][0] = 'JUMP_IF_FALSE_OR_POP'
    elif name == 'changed-latch-kind':
        at = max(i for i, row in enumerate(rows) if row[0] == 'JUMP_ABSOLUTE')
        rows[at] = ['JUMP_FORWARD', 0, at + 1]
    elif name == 'pending-return-pop':
        at = next(i for i, row in enumerate(rows) if row[0] == 'ROT_TWO' and rows[i + 1][0] == 'POP_TOP')
        rows[at + 1] = ['POP_BLOCK', 0, None]
    elif name == 'pending-return-permutation':
        at = next(i for i, row in enumerate(rows) if row[0] == 'ROT_FOUR')
        rows[at][0] = 'ROT_THREE'
    elif name == 'else-entry':
        at = next(i for i, row in enumerate(rows) if row[0] == 'JUMP_FORWARD')
        rows[at][2] += 1
    elif name == 'shared-pop-block':
        at = next(i for i, row in enumerate(rows) if row[0] == 'POP_BLOCK' and rows[i - 1][0] == 'RAISE_VARARGS')
        rows[at][0] = 'POP_EXCEPT'
    elif name == 'shared-normal-marker':
        raise_at = next(i for i, row in enumerate(rows) if row[0] == 'RAISE_VARARGS')
        at = next(i for i in range(raise_at + 1, len(rows)) if rows[i][0] in ('LOAD_CONST', 'BEGIN_FINALLY'))
        values = function.co_consts + (7,)
        rows[at] = ['LOAD_CONST', len(values) - 1, None]
        return with_child(code, 'f', recode(function, rows, co_consts=values))
    elif name == 'extended-protected-test':
        tests = [i for i, row in enumerate(rows) if row[0] == 'POP_JUMP_IF_FALSE']
        insert = tests[1] * 2
        original = function.co_code
        assert len(original) < 250 and not any(p.opname == 'EXTENDED_ARG' for p in dis.get_instructions(function))
        raw = bytearray(original[:insert] + bytes((opcode.EXTENDED_ARG, 0)) + original[insert:])
        for offset in range(0, len(original), 2):
            op, arg = original[offset:offset + 2]
            new_offset = offset + (2 if offset >= insert else 0)
            if op in dis.hasjabs:
                arg += 2 if arg >= insert else 0
            elif op in dis.hasjrel:
                target = offset + 2 + arg
                target += 2 if target >= insert else 0
                arg = target - new_offset - 2
            assert 0 <= arg < 256
            raw[new_offset:new_offset + 2] = bytes((op, arg))
        return with_child(code, 'f', changed(function, co_code=bytes(raw), co_lnotab=b''))
    else:
        raise AssertionError(name)
    return with_child(code, 'f', recode(function, rows))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--update-snapshots', action='store_true')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py3%d' % MINOR
    expected = HERE / 'k44/expected' / tag
    if args.update_snapshots:
        expected.mkdir(parents=True, exist_ok=True)
    rows = []
    codes = {}
    for source in sorted((HERE / 'k44/sources').glob('*.py')):
        name = source.stem
        code = compile(source.read_bytes(), str(source.name), 'exec', dont_inherit=True, optimize=0)
        codes[name] = code
        pyc, output = args.work / (name + '.pyc'), args.work / (name + '.py')
        write_pyc(pyc, code)
        unit = run(args.driver, pyc, output)
        result = verdict(code, unit, output)
        gap = MINOR == 9 and name == 'finally_raise'  # K92: 3.9 binding_raise (named-handler restore) now verifies
        if gap:
            target = entry(unit, 'f')
            # K63 admits the unreachable unbinding copy of binding_raise; the handler proof still refuses that body.
            assert target['outcome'] == 'fallback' and ('unreachable compiler' in target['reason']
                or (name == 'binding_raise' and 'legacy handler header or cleanup' in target['reason'])), (name, unit)
            assert result['status'] == 'incomplete', (name, result)
        else:
            assert result['status'] == 'verified' and unit['complete'], (name, unit, result)
        snapshot = expected / (name + '.py')
        if args.update_snapshots:
            snapshot.write_bytes(output.read_bytes())
        assert snapshot.read_bytes() == output.read_bytes(), (tag, name, 'snapshot')
        rows.append(dict(case=name, kind='compiler control', unit=unit, comparison=result))
    mutations = [('multi_raise', 'dead-pop-except'), ('multi_raise', 'foreign-epilogue-entry'),
                 ('multi_raise', 'changed-next-header'), ('body_raise', 'dead-pop-block'),
                 ('loop_handlers', 'different-loop-header'), ('protected_latch', 'protected-join-entry'),
                 ('protected_latch', 'stacksize'), ('guarded_loop', 'value-keeping-latch'),
                 ('loop_handlers', 'changed-latch-kind')]
    if MINOR <= 7:
        mutations.extend([('loop_else', 'else-entry'), ('protected_latch', 'extended-protected-test')])
    if MINOR == 7:
        mutations.extend([('handler_tuple', 'nested-handler-tuple'),
                          ('handler_tuple', 'nested-handler-tuple-stacksize')])
    if MINOR <= 8:
        mutations.extend([('finally_raise', 'shared-pop-block'), ('binding_raise', 'shared-pop-block'),
                          ('finally_raise', 'shared-normal-marker')])
    if MINOR >= 8:
        mutations.extend([('loop_handler_return', 'pending-return-pop'),
                          ('loop_handler_return', 'pending-return-permutation')])
    for original, name in mutations:
        code = mutated(codes[original], name)
        case = original + '-' + name
        pyc, output = args.work / (case + '.pyc'), args.work / (case + '.py')
        write_pyc(pyc, code)
        unit = run(args.driver, pyc, output)
        result = verdict(code, unit, output)
        target = entry(unit, 'f')
        if name == 'nested-handler-tuple':
            # K55 proves this AST-folded 3.7 value. Its stacksize twin must
            # still refuse; the admitted value needs full strict verification.
            assert target['outcome'] == 'structured' and unit['complete'], (name, unit, result)
            assert result['status'] == 'verified', (name, unit, result)
        else:
            assert target['outcome'] != 'structured' and target['reason'], (name, unit, result)
        assert result['status'] in ('verified', 'incomplete'), (name, result)
        assert not any(o['status'] == 'mismatch' for o in result['code_objects']), (name, result)
        rows.append(dict(case=case, kind='hand-built bytecode', unit=unit, comparison=result))
    (args.work / 'summary.json').write_text(json.dumps(dict(release=tag, cases=rows), indent=2) + '\n')
    print(tag, '%d/%d compile-only protected cases' % (len(rows), len(rows)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Own bounded legacy loop probes. Unavailable releases remain not checked."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_releases import Code, assemble, atom, pyc


def labeled(minor, rows):
    labels, at = {}, 0
    for row in rows:
        if isinstance(row, str) and row.endswith(':'):
            labels[row[:-1]] = at
        else:
            at += 2
    out = bytearray()
    for row in rows:
        if isinstance(row, str) and row.endswith(':'):
            continue
        name, arg = row if isinstance(row, tuple) else (row, 0)
        if isinstance(arg, str):
            arg = labels[arg] - (len(out) + 2 if name in ('SETUP_LOOP', 'FOR_ITER', 'JUMP_FORWARD') else 0)
        assert 0 <= arg <= 255
        out.extend(assemble(minor, (name, arg)))
    return bytes(out)


def cases(minor):
    old = minor <= 7
    setup = [('SETUP_LOOP', 'end')] if old else []
    pop = ['POP_BLOCK'] if old else []
    finish = [('LOAD_CONST', 0), 'RETURN_VALUE']
    rows = setup + ['test:', ('LOAD_NAME', 0), ('POP_JUMP_IF_FALSE', 'normal'),
                    ('LOAD_NAME', 1), ('POP_JUMP_IF_FALSE', 'body')]
    # I14: 3.8/3.9 compile a break to JUMP_ABSOLUTE (checked with compile-only
    # dis of this loop on 3.8.20 and 3.9.25) and the peephole pass never
    # respells an absolute jump relative. The case used the synthetic relative
    # spelling JUMP_FORWARD until I13; it now uses the compiler's spelling,
    # and the relative one is a required refusal below.
    head = rows
    tail = ['body:', ('LOAD_NAME', 2), ('POP_JUMP_IF_FALSE', 'assign'),
            ('JUMP_ABSOLUTE', 'test'),
            'assign:', ('LOAD_NAME', 3), ('STORE_NAME', 4), ('JUMP_ABSOLUTE', 'test'),
            'normal:'] + pop + [('LOAD_NAME', 5), ('STORE_NAME', 4), 'end:'] + finish
    rows = head + (['BREAK_LOOP'] if old else [('JUMP_ABSOLUTE', 'end')]) + tail
    yield 'while-break-continue-else', Code(minor, labeled(minor, rows),
             names=('condition', 'stop', 'skip', 'value', 'answer', 'otherwise')), True, ('while condition:', 'break', 'continue', 'else:')
    if not old:
        rows = head + [('JUMP_FORWARD', 'end')] + tail
        yield 'while-relative-break', Code(minor, labeled(minor, rows),
                 names=('condition', 'stop', 'skip', 'value', 'answer', 'otherwise')), False, ()
    if old:
        # A plain continue uses JUMP_ABSOLUTE. Keep the former synthetic
        # CONTINUE_LOOP spelling as an explicit negative provenance probe.
        raw_continue = list(rows)
        raw_continue[raw_continue.index(('JUMP_ABSOLUTE', 'test'))] = ('CONTINUE_LOOP', 'test')
        yield 'while-raw-continue-without-protection', Code(minor, labeled(minor, raw_continue),
                 names=('condition', 'stop', 'skip', 'value', 'answer', 'otherwise')), False, ()
    rows = setup + [('LOAD_NAME', 0), 'GET_ITER', 'head:', ('FOR_ITER', 'normal'), ('STORE_NAME', 1),
                    ('LOAD_NAME', 2), ('POP_JUMP_IF_FALSE', 'body')]
    head = rows
    tail = ['body:', ('LOAD_NAME', 1), ('STORE_NAME', 3), ('JUMP_ABSOLUTE', 'head'), 'normal:']
    tail += pop + [('LOAD_NAME', 4), ('STORE_NAME', 3), 'end:'] + finish
    # I14: the compiler's 3.8/3.9 spelling is POP_TOP; JUMP_ABSOLUTE (was JUMP_FORWARD).
    rows = head + (['BREAK_LOOP'] if old else ['POP_TOP', ('JUMP_ABSOLUTE', 'end')]) + tail
    yield 'for-break-else', Code(minor, labeled(minor, rows),
             names=('items', 'item', 'stop', 'answer', 'otherwise'), stack=2), True, ('for item in items:', 'break', 'else:')
    if not old:
        rows = head + ['POP_TOP', ('JUMP_FORWARD', 'end')] + tail
        yield 'for-relative-break', Code(minor, labeled(minor, rows),
                 names=('items', 'item', 'stop', 'answer', 'otherwise'), stack=2), False, ()
    rows = [('LOAD_NAME', 0), ('POP_JUMP_IF_FALSE', 'other'), ('LOAD_NAME', 1), ('STORE_NAME', 2),
            ('JUMP_FORWARD', 'end'), 'other:', ('LOAD_NAME', 3), ('STORE_NAME', 2), 'end:'] + finish
    yield 'branch-lines', Code(minor, labeled(minor, rows), names=('condition', 'left', 'answer', 'right')), True, ('if condition:', 'else:')
    for name, value, good in (('quote', "a'b", True), ('backslash', 'a\\b', False)):
        code = Code(minor, assemble(minor, ('LOAD_CONST', 0), ('FORMAT_VALUE', 0), ('STORE_NAME', 0),
                    ('LOAD_CONST', 1), 'RETURN_VALUE'), consts=(value, None), names=('answer',))
        yield 'fexpr-' + name, code, good, ()
    code = Code(minor, assemble(minor, ('LOAD_CONST', 0), ('LOAD_NAME', 0), ('FORMAT_VALUE', 0), ('BUILD_STRING', 2),
                ('FORMAT_VALUE', 0), ('STORE_NAME', 1), ('LOAD_CONST', 1), 'RETURN_VALUE'),
                consts=('level:', None), names=('value', 'answer'), stack=2)
    yield 'nested-fstring', code, True, ()
    child = Code(minor, assemble(minor, ('LOAD_CONST', 0), 'RETURN_VALUE'), flags=3, name='<lambda>')
    code = Code(minor, assemble(minor, ('LOAD_NAME', 0), ('LOAD_CONST', 0), ('LOAD_CONST', 1), ('MAKE_FUNCTION', 0),
                ('CALL_FUNCTION', 1), 'POP_TOP', ('LOAD_CONST', 2), 'RETURN_VALUE'),
                consts=(child, '<lambda>', None), names=('consume',), stack=3)
    yield 'lambda-call-argument', code, True, ('consume(',)
    if old:
        for name, rows in (
            ('orphan-break', ['BREAK_LOOP'] + finish),
            ('orphan-pop', ['POP_BLOCK'] + finish),
            ('unclosed-loop', [('SETUP_LOOP', 'end'), 'end:'] + finish),
            ('cross-block-jump', [('SETUP_LOOP', 'end'), ('JUMP_FORWARD', 'end'), 'POP_BLOCK', 'end:'] + finish),
            ('forward-continue', [('SETUP_LOOP', 'end'), ('CONTINUE_LOOP', 'pop'), 'pop:', 'POP_BLOCK', 'end:'] + finish),
            ('protected-loop', [('SETUP_LOOP', 'end'), ('SETUP_FINALLY', 'pop'), 'pop:', 'POP_BLOCK', 'end:'] + finish),
        ):
            yield name, Code(minor, labeled(minor, rows)), False, ()
        # A valid jump into a loop body still violates the block-stack contract.
        rows = [('JUMP_FORWARD', 'body'), ('SETUP_LOOP', 'end'), 'body:', 'POP_BLOCK', 'end:'] + finish
        yield 'entry-without-setup', Code(minor, labeled(minor, rows)), False, ()
        rows = [('SETUP_LOOP', 'end'), 'outer:', ('LOAD_NAME', 0), ('POP_JUMP_IF_FALSE', 'outer-pop'),
                ('SETUP_LOOP', 'end'), 'inner:', ('LOAD_NAME', 0), ('POP_JUMP_IF_FALSE', 'inner-pop'),
                ('JUMP_ABSOLUTE', 'inner'), 'inner-pop:', 'POP_BLOCK', ('JUMP_ABSOLUTE', 'outer'),
                'outer-pop:', 'POP_BLOCK', 'end:'] + finish
        yield 'nested-exit-skips-parent-pop', Code(minor, labeled(minor, rows), names=('condition',)), False, ()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True)
    parser.add_argument('--work', type=Path, required=True)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    results = []
    for minor in (6, 7, 8, 9):
        for name, code, complete, fragments in cases(minor):
            # Signed line deltas belong to co_lnotab, including 3.8/3.9.
            code.data = code.data[:-5] + atom(bytes((2, 255, 2, 1)))
            path = args.work / ('py3%d-%s.pyc' % (minor, name))
            output = path.with_suffix('.py')
            path.write_bytes(pyc(minor, code))
            proc = subprocess.run([args.driver, str(path), str(output)], capture_output=True, timeout=15)
            assert proc.returncode in (0, 2), (minor, name, proc.stderr)
            report = json.loads(proc.stdout)
            assert report['complete'] == complete, (minor, name, report)
            text = output.read_text(encoding='utf-8')
            compile(text, '<presentation-only>', 'exec', dont_inherit=True)
            for fragment in fragments:
                assert fragment in text, (minor, name, text)
            results.append(dict(release='3.%d' % minor, name=name, report=report, verification='not checked'))
    (args.work / 'results.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
    print(json.dumps(dict(cases=len(results), complete=sum(r['report']['complete'] for r in results), verification='not checked')))


if __name__ == '__main__':
    main()

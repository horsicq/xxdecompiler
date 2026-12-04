# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Own synthetic release inputs. No generated input is imported or executed."""
import argparse
import json
from pathlib import Path
import re
import random
import struct
import subprocess

HERE = Path(__file__).resolve().parent
TABLES = HERE.parents[2] / 'xxbyte' / 'src' / 'xxbyte_python_tables.c'
MAGIC = {6: 3379, 7: 3394, 8: 3413, 9: 3425, 14: 3627}


def u32(n):
    return struct.pack('<I', n & 0xffffffff)


def atom(value):
    if isinstance(value, Code):
        return value.data
    if value is None:
        return b'N'
    if type(value) is bool:
        return b'T' if value else b'F'
    if type(value) is int:
        return b'i' + u32(value)
    if type(value) is str:
        data = value.encode('utf-8')
        return b'u' + u32(len(data)) + data
    if type(value) is bytes:
        return b's' + u32(len(value)) + value
    if type(value) is tuple:
        return b'(' + u32(len(value)) + b''.join(map(atom, value))
    raise TypeError(type(value))


class Code:
    def __init__(self, minor, instructions, consts=(None,), names=(), locals=(),
                 args=0, stack=1, flags=0, name='<module>', kinds=None, kwonly=0):
        values = [args] + ([0] if minor >= 8 else []) + [kwonly]
        if minor < 11:
            values += [len(locals)]
        values += [stack, flags]
        self.data = b'c' + b''.join(map(u32, values))
        self.data += atom(instructions) + atom(consts) + atom(names) + atom(locals)
        if minor < 11:
            self.data += atom(()) + atom(())
        else:
            # 3.14 records parameter kinds in localsplus (positional 0x26, keyword-only 0x24).
            default = [0x26 if minor >= 14 and i < args else 0x24 if minor >= 14 and i < args + kwonly else 0x20
                       for i in range(len(locals))]
            self.data += atom(kinds if kinds is not None else bytes(default))
        self.data += atom('own-release-fixture.py') + atom(name)
        if minor >= 11:
            self.data += atom(name)
        self.data += u32(1)
        if minor < 11:
            self.data += atom(b'')
        else:
            units = len(instructions) // 2
            self.data += atom(bytes(0xf8 + min(8, units - at) - 1 for at in range(0, units, 8)))
            self.data += atom(b'')


def table(minor):
    content = TABLES.read_text(encoding='utf-8')
    body = content.split('static const python_op python_ops_3_%d[256] = {' % minor, 1)[1].split('};', 1)[0]
    return {name: (int(op, 16), int(caches)) for op, name, caches in
            re.findall(r'\[0x([0-9A-Fa-f]+)\] = \{XXBYTE_PYTHON_ID_(\w+), \w+, (\d+)\}', body)}


def assemble(minor, *instructions):
    rows = table(minor)
    out = bytearray()
    for instruction in instructions:
        name, arg = instruction if type(instruction) is tuple else (instruction, 0)
        op, caches = rows[name]
        chunks = [arg & 255]
        while arg > 255:
            arg >>= 8
            chunks.insert(0, arg & 255)
        for value in chunks[:-1]:
            out.extend((rows['EXTENDED_ARG'][0], value))
        out.extend((op, chunks[-1]))
        out.extend(bytes(caches * 2))
    return bytes(out)


def pyc(minor, code):
    return struct.pack('<H', MAGIC[minor]) + b'\r\n' + bytes(8 if minor == 6 else 12) + atom(code)


def fixtures():
    for minor in (6, 7, 8, 9):
        def make(*ops, **kwargs):
            return Code(minor, assemble(minor, *ops), **kwargs)
        yield minor, 'assignment', make(('LOAD_CONST', 0), ('STORE_NAME', 0), ('LOAD_CONST', 1), 'RETURN_VALUE',
                                        consts=(42, None), names=('answer',)), True, '42'
        yield minor, 'expanded-call', make(('LOAD_NAME', 0), ('LOAD_NAME', 1), ('CALL_FUNCTION_EX', 0),
                     ('STORE_NAME', 2), ('LOAD_CONST', 0), 'RETURN_VALUE', names=('func', 'args', 'answer'), stack=2), True, '*args'
        if minor < 9:
            yield minor, 'expanded-keyword-merge', make(('LOAD_NAME', 0), ('LOAD_NAME', 1), ('LOAD_NAME', 2),
                     ('LOAD_NAME', 3), ('BUILD_MAP_UNPACK_WITH_CALL', 2), ('CALL_FUNCTION_EX', 1), ('STORE_NAME', 4),
                     ('LOAD_CONST', 0), 'RETURN_VALUE', names=('func', 'args', 'left', 'right', 'answer'), stack=4), True, '**left'
            yield minor, 'ordinary-map-not-keywords', make(('LOAD_NAME', 0), ('LOAD_NAME', 1), ('LOAD_NAME', 2),
                     ('LOAD_NAME', 3), ('BUILD_MAP_UNPACK', 2), ('CALL_FUNCTION_EX', 1), ('STORE_NAME', 4),
                     ('LOAD_CONST', 0), 'RETURN_VALUE', names=('func', 'args', 'left', 'right', 'answer'), stack=4), False, None
            yield minor, 'expanded-positional-merge', make(('LOAD_NAME', 0), ('LOAD_NAME', 1), ('LOAD_NAME', 2),
                     ('BUILD_TUPLE_UNPACK_WITH_CALL', 2), ('CALL_FUNCTION_EX', 0), ('STORE_NAME', 3),
                     ('LOAD_CONST', 0), 'RETURN_VALUE', names=('func', 'left', 'right', 'answer'), stack=3), True, '*left'
        kwchild = make(('LOAD_FAST', 0), 'RETURN_VALUE', kwonly=1, locals=('value',), flags=3, name='keyword')
        yield minor, 'keyword-default', make(('LOAD_CONST', 0), ('LOAD_CONST', 1), ('BUILD_CONST_KEY_MAP', 1),
                     ('LOAD_CONST', 2), ('LOAD_CONST', 3), ('MAKE_FUNCTION', 2), ('STORE_NAME', 0),
                     ('LOAD_CONST', 4), 'RETURN_VALUE', consts=(7, ('value',), kwchild, 'keyword', None), names=('keyword',), stack=3), True, 'value=7'
        achild = make(('LOAD_FAST', 0), 'RETURN_VALUE', args=1, locals=('x',), flags=3, name='annotated')
        yield minor, 'function-annotations', make(('LOAD_NAME', 0), ('LOAD_CONST', 0), ('BUILD_CONST_KEY_MAP', 1),
                     ('LOAD_CONST', 1), ('LOAD_CONST', 2), ('MAKE_FUNCTION', 4), ('STORE_NAME', 1),
                     ('LOAD_CONST', 3), 'RETURN_VALUE', consts=(('x',), achild, 'annotated', None), names=('int', 'annotated'), stack=3), True, ': int'
        yield minor, 'wrong-annotation-payload', make(('LOAD_CONST', 0), ('LOAD_NAME', 0), ('BUILD_TUPLE', 2),
                     ('LOAD_CONST', 1), ('LOAD_CONST', 2), ('MAKE_FUNCTION', 4), ('STORE_NAME', 1),
                     ('LOAD_CONST', 3), 'RETURN_VALUE', consts=('x', achild, 'annotated', None), names=('int', 'annotated'), stack=3), False, None
        for suffix, keys, good in (('return', ('x', 'return'), True), ('unknown', ('x', 'other'), False),
                                   ('reordered', ('return', 'x'), False), ('duplicate', ('x', 'x'), False)):
            yield minor, 'annotation-keys-' + suffix, make(('LOAD_NAME', 0), ('LOAD_NAME', 1), ('LOAD_CONST', 0),
                         ('BUILD_CONST_KEY_MAP', 2), ('LOAD_CONST', 1), ('LOAD_CONST', 2), ('MAKE_FUNCTION', 4),
                         ('STORE_NAME', 2), ('LOAD_CONST', 3), 'RETURN_VALUE', consts=(keys, achild, 'annotated', None),
                         names=('int', 'str', 'annotated'), stack=3), good, '-> str' if good else None
        anonymous = make(('LOAD_CONST', 0), 'RETURN_VALUE', flags=3, name='<lambda>')
        yield minor, 'lambda-annotation-refused', make(('LOAD_NAME', 0), ('LOAD_NAME', 1), ('LOAD_CONST', 0),
                     ('BUILD_CONST_KEY_MAP', 1), ('LOAD_CONST', 1), ('LOAD_CONST', 2), ('MAKE_FUNCTION', 4),
                     ('CALL_FUNCTION', 1), 'POP_TOP', ('LOAD_CONST', 3), 'RETURN_VALUE',
                     consts=(('return',), anonymous, '<lambda>', None), names=('consume', 'int'), stack=4), False, None
        child = make(('LOAD_FAST', 0), ('LOAD_CONST', 1), 'BINARY_ADD', 'RETURN_VALUE',
                     args=1, locals=('x',), consts=(None, 1), flags=3, stack=2, name='increment')
        yield minor, 'function-default', make(('LOAD_CONST', 0), ('LOAD_CONST', 1), ('LOAD_CONST', 2),
                     ('MAKE_FUNCTION', 1), ('STORE_NAME', 0), ('LOAD_CONST', 3), 'RETURN_VALUE',
                     consts=((7,), child, 'increment', None), names=('increment',), stack=3), False, None
        yield minor, 'bad-qualname', make(('LOAD_CONST', 0), ('LOAD_CONST', 1), ('MAKE_FUNCTION', 0),
                     ('STORE_NAME', 0), ('LOAD_CONST', 2), 'RETURN_VALUE', consts=(child, 'wrong', None),
                     names=('increment',), stack=2), False, None
        yield minor, 'keyword-call', make(('LOAD_NAME', 0), ('LOAD_CONST', 0), ('LOAD_CONST', 1),
                     ('CALL_FUNCTION_KW', 1), ('STORE_NAME', 1), ('LOAD_CONST', 2), 'RETURN_VALUE',
                     names=('func', 'answer'), consts=(7, ('value',), None), stack=3), True, 'value=7'
        yield minor, 'duplicate-keyword', make(('LOAD_NAME', 0), ('LOAD_CONST', 0), ('LOAD_CONST', 1),
                     ('LOAD_CONST', 2), ('CALL_FUNCTION_KW', 2), ('STORE_NAME', 1), ('LOAD_CONST', 3), 'RETURN_VALUE',
                     names=('func', 'answer'), consts=(7, 8, ('value', 'value'), None), stack=4), False, None
        for opname in (('BUILD_LIST_UNPACK', 'BUILD_TUPLE_UNPACK', 'BUILD_SET_UNPACK', 'BUILD_MAP_UNPACK') if minor < 9 else ()):
            yield minor, opname.lower(), make(('LOAD_NAME', 0), ('LOAD_NAME', 1), (opname, 2),
                     ('STORE_NAME', 2), ('LOAD_CONST', 0), 'RETURN_VALUE', names=('left', 'right', 'answer'), stack=2), True, 'left'
        if minor >= 7:
            yield minor, 'method', make(('LOAD_NAME', 0), ('LOAD_METHOD', 1), ('LOAD_CONST', 0), ('CALL_METHOD', 1),
                     ('STORE_NAME', 2), ('LOAD_CONST', 1), 'RETURN_VALUE', names=('obj', 'method', 'answer'),
                     consts=(7, None), stack=3), True, '.method'
        for opname in (('SETUP_LOOP', 'BREAK_LOOP', 'CONTINUE_LOOP') if minor < 8 else ()) + ('SETUP_FINALLY',):
            # Jump operand zero targets the following instruction. Shape remains a fallback.
            yield minor, opname.lower(), make((opname, 0), ('LOAD_CONST', 0), 'RETURN_VALUE', stack=6), False, None
        protocols = ['YIELD_FROM']
        if minor < 9:
            protocols += ['WITH_CLEANUP_START', 'WITH_CLEANUP_FINISH', 'END_FINALLY']
        if minor == 8:
            protocols += ['BEGIN_FINALLY', 'CALL_FINALLY', 'POP_FINALLY']
        if minor == 9:
            protocols += ['RERAISE', 'JUMP_IF_NOT_EXC_MATCH']
        for opname in protocols:
            yield minor, opname.lower(), make((opname, 0), ('LOAD_CONST', 0), 'RETURN_VALUE', stack=8), False, None
    minor = 14
    def make(*ops, **kwargs):
        return Code(minor, assemble(minor, *ops), **kwargs)
    # 3.14 pools keep slot zero even when unused: the first generated constant
    # (a small integer or a folded literal's first part) stays there.
    for value in (0, 7, 255):
        yield minor, 'small-%d' % value, make(('RESUME', 0), ('LOAD_SMALL_INT', value), ('STORE_NAME', 0),
                    ('LOAD_CONST', 1), 'RETURN_VALUE', names=('answer',), consts=(value, None)), True, str(value)
    yield minor, 'small-out-of-range', make(('LOAD_SMALL_INT', 256), ('STORE_NAME', 0), ('LOAD_CONST', 0),
                'RETURN_VALUE', names=('answer',)), False, None
    yield minor, 'subscription', make(('LOAD_NAME', 0), ('LOAD_NAME', 1), ('BINARY_OP', 26), ('STORE_NAME', 2),
                ('LOAD_CONST', 0), 'RETURN_VALUE', names=('obj', 'index', 'answer'), stack=2), True, '[index]'
    yield minor, 'call', make(('LOAD_NAME', 0), 'PUSH_NULL', ('LOAD_SMALL_INT', 7), ('CALL', 1), ('STORE_NAME', 1),
                ('LOAD_CONST', 1), 'RETURN_VALUE', names=('func', 'answer'), consts=(7, None), stack=3), True, '(7)'
    yield minor, 'call-kw', make(('LOAD_NAME', 0), 'PUSH_NULL', ('LOAD_SMALL_INT', 7), ('LOAD_CONST', 1), ('CALL_KW', 1),
                ('STORE_NAME', 1), ('LOAD_CONST', 2), 'RETURN_VALUE', names=('func', 'answer'), consts=(7, ('value',), None),
                stack=4), True, 'value=7'
    yield minor, 'not-taken', make('NOT_TAKEN', ('LOAD_SMALL_INT', 7), ('STORE_NAME', 0), ('LOAD_CONST', 1),
                'RETURN_VALUE', names=('answer',), consts=(7, None)), False, 'NOT_TAKEN'
    for op in ('LOAD_FAST_BORROW_LOAD_FAST_BORROW', 'LOAD_FAST_LOAD_FAST'):
        child = make((op, 1), ('BINARY_OP', 0), 'RETURN_VALUE', consts=(None,), args=2, locals=('x', 'y'),
                     flags=3, stack=2, name='add')
        # 3.14 borrows both operands here; an unborrowed pair records hidden
        # compiler structure that "x + y" cannot reproduce, so it is refused.
        borrowed = op.startswith('LOAD_FAST_BORROW')
        yield minor, op.lower(), make(('LOAD_CONST', 0), 'MAKE_FUNCTION', ('STORE_NAME', 0), ('LOAD_CONST', 1),
                     'RETURN_VALUE', consts=(child, None), names=('add',)), borrowed, 'def add(x, y)' if borrowed else None
    child = make(('LOAD_FAST_BORROW', 0), 'RETURN_VALUE', args=1, locals=('x',), flags=3, name='identity')
    yield minor, 'borrow', make(('LOAD_CONST', 0), 'MAKE_FUNCTION', ('STORE_NAME', 0), ('LOAD_CONST', 1),
                'RETURN_VALUE', consts=(child, None), names=('identity',)), True, 'return x'
    # The defaults tuple is folded after code generation: (7, code, None, (7,)).
    yield minor, 'function-default-attribute', make(('LOAD_CONST', 3), ('LOAD_CONST', 1), 'MAKE_FUNCTION',
                ('SET_FUNCTION_ATTRIBUTE', 1), ('STORE_NAME', 0), ('LOAD_CONST', 2), 'RETURN_VALUE',
                consts=(7, child, None, (7,)), names=('identity',), stack=2), True, 'x=7'
    # Template string and interpolation tuples are folded too; the first
    # string stays in slot zero, as CPython 3.14 compiles t'' and t'..{name}..'.
    def template(literal):
        return make(('LOAD_CONST', 2), ('LOAD_CONST', 3), 'BUILD_TEMPLATE', ('STORE_NAME', 0),
                    ('LOAD_CONST', 1), 'RETURN_VALUE', consts=(literal, None, (literal,), ()), names=('answer',), stack=2)
    yield minor, 'template-empty', template(""), True, "t''"
    for name, strings, expression, good in (
            ('template-name', ('Hello ', '!'), 'name', True),
            ('template-braces', ('left{', '}right'), 'name', True),
            ('template-spelling-mismatch', ('Hello ', '!'), 'other', False),
            ('template-wrong-strings-count', (), 'name', False),
            ('template-nontext-expression', ('Hello ', '!'), 7, False)):
        yield minor, name, make(('LOAD_CONST', 3), ('LOAD_NAME', 0), ('LOAD_CONST', 1), ('BUILD_INTERPOLATION', 2),
                    ('BUILD_TUPLE', 1), 'BUILD_TEMPLATE', ('STORE_NAME', 1), ('LOAD_CONST', 2), 'RETURN_VALUE',
                    consts=(strings[0] if strings else '', expression, None, strings), names=('name', 'answer'),
                    stack=3), good, '{name}' if good else None
    yield minor, 'template-escaped-literal', template("quote' braces{} slash\\\n"), True, '\\x0a'
    for name, literal, fragment in (('template-unicode', '\u00e9', '\\u00e9'), ('template-nul', '\0', '\\x00')):
        yield minor, name, template(literal), True, fragment
    yield minor, 'template-conversion-refused', make(('BUILD_INTERPOLATION', 2), ('LOAD_CONST', 0),
                'RETURN_VALUE', stack=3), False, None
    body = make(('LOAD_NAME', 0), ('STORE_NAME', 1), ('LOAD_CONST', 0), ('STORE_NAME', 2),
                ('LOAD_SMALL_INT', 1), ('STORE_NAME', 3), ('LOAD_CONST', 1), ('STORE_NAME', 4), ('LOAD_CONST', 2),
                'RETURN_VALUE', consts=('Box', (), None), names=('__name__', '__module__', '__qualname__', '__firstlineno__', '__static_attributes__'), name='Box')
    # The body equals CPython 3.14's own "class Box: pass"; the release row recovers it.
    yield minor, 'class-plumbing', make('LOAD_BUILD_CLASS', 'PUSH_NULL', ('LOAD_CONST', 0), 'MAKE_FUNCTION',
                ('LOAD_CONST', 1), ('CALL', 2), ('STORE_NAME', 0), ('LOAD_CONST', 2), 'RETURN_VALUE',
                consts=(body, 'Box', None), names=('Box',), stack=4), True, 'class Box'
    yield minor, 'eager-annotation-attribute-refused', make(('SET_FUNCTION_ATTRIBUTE', 4), ('LOAD_CONST', 0), 'RETURN_VALUE', stack=2), False, None
    for opname in ('LOAD_SPECIAL', 'POP_ITER', 'BUILD_TEMPLATE', 'BUILD_INTERPOLATION', 'SET_FUNCTION_ATTRIBUTE'):
        yield minor, opname.lower(), make((opname, 16 if opname == 'SET_FUNCTION_ATTRIBUTE' else 0),
                    ('LOAD_CONST', 0), 'RETURN_VALUE', stack=8), False, None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    snapshot_document = json.loads((HERE / 'release_snapshots.json').read_text(encoding='utf-8'))
    snapshots = dict(snapshot_document['sources'])
    # K17 compiler-proven spelling gains use a separate snapshot file.
    call_snapshots = json.loads((HERE / 'release_syntax/release_call_snapshots.json').read_text(encoding='utf-8'))
    snapshots.update(call_snapshots['sources'])
    override_path = HERE / 'legacy_strict' / 'release_overrides.json'
    override_document = json.loads(override_path.read_text(encoding='utf-8'))
    overrides = override_document['snapshots']
    results = []
    for minor, name, code, complete, fragment in fixtures():
        path = args.work / ('py3%d-%s.pyc' % (minor, name))
        output = path.with_suffix('.py')
        path.write_bytes(pyc(minor, code))
        proc = subprocess.run([args.driver, str(path), str(output)], capture_output=True, timeout=15)
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr.decode(errors='replace'))
        report = json.loads(proc.stdout)
        text = output.read_text(encoding='utf-8')
        assert report['complete'] == complete, (minor, name, report)
        if complete:
            key = 'py3%d-%s' % (minor, name)
            selected = overrides if key in overrides else snapshots
            if args.update_snapshots:
                selected[key] = text
            assert text == selected[key], (minor, name, text)
        if fragment:
            assert fragment in text, (minor, name, text)
        # This is a syntax check with the host interpreter, never verification of another release.
        if not (minor == 14 and complete and name.startswith('template-')):
            compile(text, 'presentation.py', 'exec', dont_inherit=True)
        results.append({'release': '3.%d' % minor, 'name': name, 'complete': complete, 'status': 'not checked', 'report': report})
    if args.update_snapshots:
        snapshot_document['sources'].update({k: v for k, v in snapshots.items() if k not in call_snapshots['sources']})
        call_snapshots['sources'].update({k: snapshots[k] for k in call_snapshots['sources']})
        (HERE / 'release_snapshots.json').write_text(json.dumps(snapshot_document, indent=2, sort_keys=True) + '\n', encoding='utf-8')
        (HERE / 'release_syntax/release_call_snapshots.json').write_text(json.dumps(call_snapshots, indent=2, sort_keys=True) + '\n', encoding='utf-8')
        override_path.write_text(json.dumps(override_document, indent=2) + '\n', encoding='utf-8')
    hostile = []
    rng = random.Random(8)
    for minor in (6, 7, 8, 9, 14):
        valid = pyc(minor, Code(minor, assemble(minor, ('LOAD_CONST', 0), 'RETURN_VALUE')))
        mutations = [('truncate-%d' % n, valid[:n]) for n in (0, 1, 3, 4, 11, 15, len(valid)-1)]
        for n in range(32):
            data = bytearray(valid)
            at = rng.randrange(len(data))
            data[at] ^= rng.randrange(1, 256)
            mutations.append(('mutate-%d' % n, bytes(data)))
        underflow = Code(minor, assemble(minor, 'POP_TOP', ('LOAD_CONST', 0), 'RETURN_VALUE'))
        mutations.append(('underflow', pyc(minor, underflow)))
        if minor == 14:
            mutations.append(('missing-cache', pyc(minor, Code(minor, bytes((0x2c, 0, 0x23, 0)), stack=2))))
        for name, data in mutations:
            path = args.work / ('hostile-3%d-%s.pyc' % (minor, name))
            path.write_bytes(data)
            output = path.with_suffix('.py')
            proc = subprocess.run([args.driver, str(path), str(output)], capture_output=True, timeout=15)
            assert proc.returncode in (0, 1, 2), (minor, name, proc.returncode)
            assert len(proc.stdout) + len(proc.stderr) <= 16 * 1024 * 1024
            if name in ('underflow', 'missing-cache'):
                assert proc.returncode != 0, (minor, name)
            hostile.append({'release': minor, 'name': name, 'returncode': proc.returncode})
    # An explicit budget refusal is required even on an otherwise complete module.
    path = args.work / 'py36-assignment.pyc'
    proc = subprocess.run([args.driver, str(path), str(args.work / 'limited.py'), '1'], capture_output=True, timeout=15)
    assert proc.returncode in (1, 2), proc.stdout
    (args.work / 'results.json').write_text(json.dumps({'fixtures': results, 'hostile': hostile}, indent=2), encoding='utf-8')
    print(json.dumps({'cases': len(results), 'complete': sum(r['complete'] for r in results), 'hostile': len(hostile), 'budget': 1, 'status': 'not checked'}))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

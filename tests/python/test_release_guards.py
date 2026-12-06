# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Fail-closed proof guards on the releases outside 3.10-3.13 (compile only).

Runs under one matching interpreter: CPython 2.7, 3.6-3.9 or 3.14. Each case
is a code object the compiler cannot emit (one mutated field of compiled
original source) or a compiler-produced binding case. The native driver must
never publish it as recovered source: the mutated object is refused, or every
structured object is verified by the strict comparator. The unmutated control
next to each case must keep its recovery. No fixture or output is executed.
"""
from __future__ import print_function
import argparse
import dis
import io
import json
import marshal
import os
import subprocess
import struct
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
V = sys.version_info[:2]
PY2 = V[0] == 2
FIELDS27 = ('argcount', 'nlocals', 'stacksize', 'flags', 'code', 'consts', 'names', 'varnames', 'filename', 'name',
            'firstlineno', 'lnotab', 'freevars', 'cellvars')
FIELDS3 = ('argcount', 'kwonlyargcount', 'nlocals', 'stacksize', 'flags', 'code', 'consts', 'names', 'varnames',
           'filename', 'name', 'firstlineno', 'lnotab', 'freevars', 'cellvars')


def replace(code, **changes):
    """code.replace for every release (3.6/3.7 and 2.7 have no such method)."""
    if hasattr(code, 'replace'):
        result = code.replace(**changes)
        if V >= (3, 14) and code.co_argcount + code.co_kwonlyargcount + bool(code.co_flags & 12):
            # CodeType.replace reconstructs localsplus without 3.14 argument
            # kind bits. Preserve those compiler facts in our mutated data.
            kinds = [32 | (64 if n in result.co_cellvars else 0) for n in result.co_varnames]
            kinds += [64 for n in result.co_cellvars if n not in result.co_varnames]
            kinds += [128] * len(result.co_freevars)
            before = bytes(kinds)
            total = result.co_argcount + result.co_kwonlyargcount
            for i in range(total):
                kinds[i] |= 2 if i < result.co_posonlyargcount else 6 if i < result.co_argcount else 4
            if result.co_flags & 4:
                kinds[total] |= 10
                total += 1
            if result.co_flags & 8:
                kinds[total] |= 12
            payload = marshal.dumps(result)
            matches = [bytes((tag,)) + struct.pack('<I', len(kinds)) + before for tag in (115, 243)]
            pattern = next(p for p in matches if payload.count(p) == 1)
            result = marshal.loads(payload.replace(pattern, pattern[:-len(kinds)] + bytes(kinds), 1))
        return result
    values = [changes.get('co_' + name, getattr(code, 'co_' + name)) for name in (FIELDS27 if PY2 else FIELDS3)]
    return types.CodeType(*values)


def rebuild(code, name, change):
    """Apply change to the unique nested code object called name."""
    hits = []
    def walk(node):
        consts = []
        for value in node.co_consts:
            if isinstance(value, types.CodeType):
                value = walk(value)
            consts.append(value)
        node = replace(node, co_consts=tuple(consts))
        if node.co_name == name:
            hits.append(1)
            node = change(node)
        return node
    result = walk(code)
    assert len(hits) == 1, (name, len(hits))
    return result


def module(source):
    return compile(source, '<release-guard>', 'exec', 0, True)


def magic():
    if PY2:
        import imp
        return imp.get_magic()
    import importlib.util
    return importlib.util.MAGIC_NUMBER


def write_pyc(path, code):
    header = magic() + b'\0' * (4 if PY2 else 8 if V < (3, 7) else 12)
    with io.open(path, 'wb') as stream:
        stream.write(header + marshal.dumps(code))


LAMBDA = 'f = lambda a: a\n'
PARAMETERS = 'def repeated(a, b):\n    return a\n'
CLASS = '''def outer():
    x = 1
    class C:
        z = 2
        y = x
    return C
'''
GLOBAL_CHILD = '''def outer():
    x = 41
    def capture():
        return x
    def middle(values):
        global x
        return (x for item in values)
    return capture, middle
'''
LOOP = '''def f(values):
    for item in values:
        use(item)
'''
COMPARE = '''def f(a, b):
    return a < b
'''


def lambda_doc():
    def change(code):
        if V >= (3, 14):
            return replace(code, co_flags=code.co_flags | 0x4000000)
        assert code.co_consts and code.co_consts[0] is None, code.co_consts
        return replace(code, co_consts=('doc',) + tuple(code.co_consts[1:]))
    return rebuild(module(LAMBDA), '<lambda>', change)


def duplicate_parameters():
    def change(code):
        assert code.co_varnames[:2] == ('a', 'b'), code.co_varnames
        return replace(code, co_varnames=('a', 'a') + tuple(code.co_varnames[2:]))
    return rebuild(module(PARAMETERS), 'repeated', change)


def class_store():
    def change(code):
        assert 'z' in code.co_names and 'x' in code.co_freevars, (code.co_names, code.co_freevars)
        return replace(code, co_names=tuple('x' if n == 'z' else n for n in code.co_names))
    return rebuild(module(CLASS), 'C', change)


def patched(source, name, opname, operation):
    """Change the first instruction called opname in the code object called name."""
    def change(code):
        raw = bytearray(code.co_code)
        rows = [i for i in dis.get_instructions(code) if i.opname == opname]
        assert rows, (opname, [i.opname for i in dis.get_instructions(code)])
        operation(raw, rows[0])
        return replace(code, co_code=bytes(raw))
    return lambda: rebuild(module(source), name, change)


def no_interrupt(raw, row):
    raw[row.offset] = dis.opmap['JUMP_BACKWARD_NO_INTERRUPT']


def flip_mask(raw, row):
    raw[row.offset + 1] ^= 1


# name, builder, refused object names, structured object names, releases (None = all of this test)
LEGACY = ((3, 6), (3, 7), (3, 8), (3, 9))
CASES = [
    ('lambda_doc', lambda_doc, ['<lambda>'], [], LEGACY + ((3, 14),)),
    ('lambda_plain', lambda: module(LAMBDA), [], ['<lambda>'], LEGACY + ((3, 14),)),
    ('parameters_duplicate', duplicate_parameters, ['repeated'], [], None),
    ('parameters_plain', lambda: module(PARAMETERS), [], ['repeated'], None),
    ('class_store', class_store, ['C'], [], LEGACY + ((3, 14),)),
    ('class_plain', lambda: module(CLASS), [], [], LEGACY + ((3, 14),)),
    ('global_child', lambda: module(GLOBAL_CHILD), [], [], LEGACY + ((3, 14),)),
    ('loop_no_interrupt', patched(LOOP, 'f', 'JUMP_BACKWARD', no_interrupt), ['f'], [], ((3, 14),)),
    ('loop_plain', lambda: module(LOOP), [], [], ((3, 14),)),
    ('compare_mask', patched(COMPARE, 'f', 'COMPARE_OP', flip_mask), ['f'], [], ((3, 14),)),
    ('compare_plain', lambda: module(COMPARE), [], ['f'], ((3, 14),)),
]


# Integration controls are authored compiler probes, never corpus copies.
PROTECTED_LOOP = """def protected_loop(values, consume):
    for value in values:
        try:
            item = value[0]
        except LookupError:
            item = None
        consume(item)
"""
THREADED_HANDLER = """def threaded_handler(values, transform, consume):
    for value in values:
        try:
            item = transform(value)
        except LookupError:
            consume(None)
        else:
            consume(item)
"""
LITERAL_RETURN = """def literal_return(action):
    try:
        action()
        return 2
    except KeyError:
        action()
    except TypeError:
        return 3
"""
WITH_LOOP = """def with_loop(values, manager, consume):
    for value in values:
        with manager(value):
            consume(value)
"""
LONG_FALLBACK = ('def opaque(cm, touch):\n    with cm:\n        touch(b"\\x80\\xff")\n' +
                 ''.join('        touch(%d)\n' % i for i in range(160)) +
                 'def defaulted(a=2, b=3):\n    return a + b\n')

def retained_assert(raw, row):
    raw[row.offset] = dis.opmap['JUMP_IF_FALSE_OR_POP']
    # The ordinary false edge enters AssertionError. Retain the value and
    # enter the immediately preceding popping true test instead.
    raw[row.offset + 1] = row.argval - 2

CASES += [
    ('protected_loop', lambda: module(PROTECTED_LOOP), [], ['protected_loop'], LEGACY),
    ('threaded_handler', lambda: module(THREADED_HANDLER), [], [], LEGACY),
    ('literal_return', lambda: module(LITERAL_RETURN), [], ['literal_return'], ((3, 8), (3, 9))),
    ('with_loop', lambda: module(WITH_LOOP), [], ['with_loop'], ((3, 9),)),
    ('long_with_control', lambda: module(LONG_FALLBACK), [], ['<module>', 'opaque', 'defaulted'], ((3, 6), (3, 7), (3, 8))),
    ('long_async_fallback', lambda: module(LONG_FALLBACK.replace('def opaque(', 'async def opaque(', 1).replace('    with cm:', '    async with cm:', 1)), [], ['<module>', 'opaque', 'defaulted'], ((3, 6), (3, 7), (3, 8))),
    ('assert_retained', patched('def f(a,b):\n    assert a and b, "message"\n', 'f',
                               'POP_JUMP_IF_FALSE', retained_assert), ['f'], [], ((3, 6),)),
]

# Matching compiler experiments for the adjacent explicit/natural continue
# edges. Both truth orientations must retain the exact conditional opcode.
for _label, _test in [('equal', 'item == marker'), ('not_equal', 'not (item == marker)'),
                      ('member', 'item in marker'), ('not_member', 'item not in marker')]:
    _source = ('def adjacent_continue(values, marker, touch):\n'
               '    for item in values:\n'
               '        touch(item)\n'
               '        if ' + _test + ':\n'
               '            continue\n'
               '    return marker\n')
    CASES.append(('adjacent_continue_' + _label, lambda source=_source: module(source),
                  [], ['adjacent_continue'], ((3, 14),)))


def compare(original, source, unit):
    flags = ['-E', '-s', '-B'] if PY2 else ['-I', '-B']
    proc = subprocess.Popen([sys.executable] + flags + [os.path.join(HERE, 'compare_code.py'), '--original', original,
                             '--source', source, '--unit-report', unit, '--json'],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    out, err = proc.communicate()
    assert proc.returncode in (0, 1, 2), (proc.returncode, err)
    return json.loads(out.decode('utf-8'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True)
    parser.add_argument('--work', required=True)
    args = parser.parse_args()
    assert V == (2, 7) or (3, 6) <= V <= (3, 9) or V == (3, 14), V
    if not os.path.isdir(args.work):
        os.makedirs(args.work)
    rows = []
    for name, build, refused, structured, releases in CASES:
        if releases is not None and V not in releases:
            continue
        code = build()
        stem = os.path.join(args.work, name)
        write_pyc(stem + '.pyc', code)
        proc = subprocess.Popen([args.driver, stem + '.pyc', stem + '.py'], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        out, err = proc.communicate()
        if proc.returncode == 1 and not out:
            # The whole input was rejected by validation: nothing was published.
            assert refused, (name, err)
            rows.append(dict(name=name, outcome='input rejected'))
            continue
        assert proc.returncode in (0, 2), (name, proc.returncode, err)
        unit = json.loads(out.decode('utf-8'))
        if unit['failed']:
            # Some opcode mutations violate cache/operand layout before source
            # recovery. Validation refusal must publish no structured body.
            assert refused and unit['structured'] == 0, (name, unit)
            assert all(row['reason'] for row in unit['code_objects'] if row['outcome'] == 'failed'), (name, unit)
            with io.open(stem + '.py', 'rb') as stream:
                compile(stream.read(), name, 'exec', 0, True)
            rows.append(dict(name=name, outcome='validation rejected', unit=unit))
            continue
        with io.open(stem + '.unit.json', 'w', encoding='utf-8') as stream:
            stream.write(json.dumps(unit) if not PY2 else unicode(json.dumps(unit)))
        with io.open(stem + '.py', 'rb') as stream:
            compile(stream.read(), name, 'exec', 0, True)
        result = compare(stem + '.pyc', stem + '.py', stem + '.unit.json')
        assert result['status'] in ('verified', 'incomplete'), (name, result.get('reason'), unit)
        verified = sum(1 for row in result.get('code_objects', ()) if row['status'] == 'verified')
        # Every structured object is independently verified: nothing wrong is published.
        assert verified == unit['structured'], (name, unit, result)
        outcomes = dict((row['qualified_name'].split('.')[-1], row) for row in unit['code_objects'])
        for target in refused:
            assert outcomes[target]['outcome'] == 'fallback' and outcomes[target]['reason'], (name, target, outcomes[target])
        for target in structured:
            assert outcomes[target]['outcome'] == 'structured', (name, target, outcomes[target])
        rows.append(dict(name=name, outcome=''.join(row['outcome'][0] for row in unit['code_objects']),
                         reasons=[row['reason'] for row in unit['code_objects'] if row['reason']]))
    assert rows
    print(json.dumps(dict(release='%d.%d' % V, cases=rows), indent=1))
    return 0


if __name__ == '__main__':
    sys.exit(main())

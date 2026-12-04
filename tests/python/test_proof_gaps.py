# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only proof-gap counterexamples: a structured claim must not depend on the comparator.

Every case is a code object that an earlier recovery proof accepted although the printed source
does not compile back to it. Most are hand-built or mutated bytecode that CPython cannot emit.
Each must be refused with a named reason or be printed so that it verifies strictly; the
unmutated compiler form next to it must keep its recovery. Nothing is executed or imported.
"""
import argparse
import dis
import importlib.util
import json
import marshal
import opcode
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle

MINOR = sys.version_info[1]
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
JUMPS = set(getattr(dis, 'hasjump', ())) | set(dis.hasjrel) | set(dis.hasjabs)


def tree(code):
    yield code
    for child in code.co_consts:
        if type(child) is types.CodeType:
            yield from tree(child)


def qualname(code, parent=None):
    return getattr(code, 'co_qualname', code.co_name)


def rebuild(code, name, change):
    """Return code with every descendant called name replaced by change(descendant)."""
    consts = tuple(rebuild(c, name, change) if type(c) is types.CodeType else c for c in code.co_consts)
    code = code.replace(co_consts=consts)
    return change(code) if code.co_name == name else code


def caches(op):
    table = getattr(opcode, '_inline_cache_entries', None)
    if table is None:
        return 0
    if isinstance(table, dict):
        return table.get(opcode.opname[op], 0)
    return table[op]


def decode(code):
    """Instructions as dictionaries; a jump holds the index of its target instruction."""
    raw, rows, at, extended, start = code.co_code, [], 0, 0, 0
    while at < len(raw):
        op, arg = raw[at], raw[at + 1] | extended
        if op == opcode.EXTENDED_ARG:
            extended = arg << 8
            at += 2
            continue
        size = 2 + 2 * caches(op)
        rows.append(dict(name=opcode.opname[op], arg=arg, offset=start, end=at + size, target=None))
        at += size
        extended, start = 0, at
    starts = {row['offset']: index for index, row in enumerate(rows)}
    for row in rows:
        op = opcode.opmap[row['name']]
        if op not in JUMPS:
            continue
        if op in dis.hasjabs and MINOR == 10:
            target = row['arg'] * 2
        elif 'BACKWARD' in row['name']:
            target = row['end'] - row['arg'] * 2
        else:
            target = row['end'] + row['arg'] * 2
        row['target'] = starts[target]
    return rows


def assemble(rows):
    """Encode decoded instructions again and resolve their jump targets."""
    sizes = [2 + 2 * caches(opcode.opmap[row['name']]) for row in rows]
    args = [row['arg'] for row in rows]
    for _ in range(16):
        offsets, at = [], 0
        for size, arg in zip(sizes, args):
            prefix = 0
            while arg >> (8 * (prefix + 1)):
                prefix += 1
            offsets.append(at)
            at += 2 * prefix + size
        offsets.append(at)
        fresh = []
        for index, row in enumerate(rows):
            if row['target'] is None:
                fresh.append(row['arg'])
                continue
            op, target, end = opcode.opmap[row['name']], offsets[row['target']], offsets[index + 1]
            if op in dis.hasjabs and MINOR == 10:
                fresh.append(target // 2)
            elif 'BACKWARD' in row['name']:
                fresh.append((end - target) // 2)
            else:
                fresh.append((target - end) // 2)
        if fresh == args:
            break
        args = fresh
    else:
        raise AssertionError('jump relocation did not converge')
    out = bytearray()
    for row, arg, size in zip(rows, args, sizes):
        assert arg >= 0, (row, arg)
        for shift in (24, 16, 8):
            if arg >> shift:
                out += bytes((opcode.EXTENDED_ARG, (arg >> shift) & 255))
        out += bytes((opcode.opmap[row['name']], arg & 255)) + bytes(size - 2)
    return bytes(out)


def no_lines(size):
    """A valid line table that gives no location to any instruction."""
    if MINOR == 10:
        out, left = bytearray(), size
        while left:
            step = min(left, 254)
            out += bytes((step, 0x80))
            left -= step
        return bytes(out)
    out, left = bytearray(), size // 2
    while left:
        step = min(left, 8)
        out.append(0x80 | (15 << 3) | (step - 1))
        left -= step
    return bytes(out)


def recode(code, rows, **more):
    raw = assemble(rows)
    return code.replace(co_code=raw, co_linetable=no_lines(len(raw)), **more)


def ins(name, arg=0, target=None):
    return dict(name=name, arg=arg, target=target)


def table_parse(data):
    rows, values, value = [], [], 0
    for byte in data:
        value = (value << 6) | (byte & 63)
        if not byte & 64:
            values.append(value)
            value = 0
    for at in range(0, len(values), 4):
        start, length, target, packed = values[at:at + 4]
        rows.append([start * 2, (start + length) * 2, target * 2, packed >> 1, packed & 1])
    return rows


def table_build(rows):
    out = bytearray()
    for start, end, target, depth, lasti in rows:
        for position, value in enumerate((start // 2, (end - start) // 2, target // 2, (depth << 1) | lasti)):
            chunks = [value & 63]
            while value >> 6:
                value >>= 6
                chunks.append(value & 63)
            chunks.reverse()
            for index, chunk in enumerate(chunks):
                out.append(chunk | (64 if index + 1 < len(chunks) else 0) | (128 if not position and not index else 0))
    return bytes(out)


def module(source, name='<proof-gap>'):
    return compile(source, name, 'exec', dont_inherit=True, optimize=0)


# ---------------------------------------------------------------- cases

def fast_parallel(targets):
    """R1/K12-1: three reversed STORE_FAST with a repeated destination slot."""
    def build():
        if MINOR < 11:
            return None
        names = ('a', 'b', 'c') + tuple(sorted(set(targets)))
        base = module('def f(a, b, c):\n    %s\n    return x\n' % '\n    '.join('%s = a' % n for n in names[3:]))
        def change(code):
            assert code.co_varnames == names, code.co_varnames
            rows = [ins('RESUME'), ins('LOAD_FAST', 0), ins('LOAD_FAST', 1), ins('LOAD_FAST', 2)]
            # Source order t0, t1, t2 = a, b, c without SWAP stores t2 first.
            rows += [ins('STORE_FAST', names.index(t)) for t in reversed(targets)]
            rows += [ins('LOAD_FAST', names.index('x')), ins('RETURN_VALUE')]
            return recode(code, rows, co_stacksize=3)
        return rebuild(base, 'f', change)
    return build


def source_call(constant):
    """R1/K12-2: 3.10 LOAD_ATTR/CALL_FUNCTION on a local with an arbitrary constant slot zero."""
    def build():
        if MINOR != 10:
            return None
        base = module('def f(obj):\n    return obj.m()\n')
        def change(code):
            rows = [ins('LOAD_FAST', 0), ins('LOAD_ATTR', 0), ins('CALL_FUNCTION', 0), ins('RETURN_VALUE')]
            return recode(code, rows, co_consts=(constant,), co_names=('m',), co_stacksize=1)
        return rebuild(base, 'f', change)
    return build


def lambda_doc(doc, source='f = lambda: 17 if True else 19\n', minimum=12):
    """R2/K13: a lambda (late-folded return or plain) whose docstring slot holds a string."""
    def build():
        if MINOR < minimum:
            return None
        base = module(source)
        def change(code):
            assert code.co_consts[0] is None, code.co_consts
            return code.replace(co_consts=(doc,) + code.co_consts[1:])
        return rebuild(base, '<lambda>', change) if doc is not None else base
    return build


WHILE = 'def f(a, b, c, emit):\n    while a < b and c:\n        emit()\n    return a\n'
FOR = 'def f(values, emit):\n    for value in values:\n        emit(value)\n    return values\n'


def backedge(source, mutate=True):
    """R2/K15-1: the loop latch replaced by JUMP_BACKWARD_NO_INTERRUPT."""
    def build():
        base = module(source)
        if MINOR < 11:
            return None
        def change(code):
            rows = decode(code)
            latches = [i for i, row in enumerate(rows) if row['name'] == 'JUMP_BACKWARD']
            if not latches:
                return None
            row = rows[latches[-1]]
            if caches(opcode.opmap['JUMP_BACKWARD']):
                # 3.13: the latch has a cache entry and the replacement has none.
                index = latches[-1]
                for other in rows:
                    if other['target'] is not None and other['target'] > index:
                        other['target'] += 1
                rows.insert(index, ins('NOP'))
            row['name'] = 'JUMP_BACKWARD_NO_INTERRUPT'
            return recode(code, rows)
        if not mutate:
            return base
        found = []
        def guarded(code):
            fresh = change(code)
            found.append(fresh is not None)
            return fresh if fresh is not None else code
        result = rebuild(base, 'f', guarded)
        return result if any(found) else None
    return build


def compare_bits(source, which):
    """R2/K15-2: a COMPARE_OP whose specialization mask bit differs from the compiler's."""
    def build():
        if MINOR < 12:
            return None
        def change(code):
            raw = bytearray(code.co_code)
            rows = [row for row in decode(code) if row['name'] == 'COMPARE_OP']
            row = rows[which]
            assert row['arg'] < 256
            raw[row['offset'] + 1] ^= 1
            return code.replace(co_code=bytes(raw))
        return rebuild(module(source), 'f', change)
    return build


CHAIN = 'def f(a, b, c, emit):\n    if a < b < c:\n        emit()\n'


def raw_falloff(which):
    """R2/K15-3: RETURN_CONST None spelled as LOAD_CONST None, RETURN_VALUE on chosen exits."""
    def build():
        if MINOR < 12:
            return None
        def change(code):
            rows = decode(code)
            exits = [i for i, row in enumerate(rows) if row['name'] == 'RETURN_CONST']
            assert len(exits) == 3, [row['name'] for row in rows]
            for index in reversed([exits[i] for i in which]):
                for other in rows:
                    if other['target'] is not None and other['target'] > index:
                        other['target'] += 1
                rows[index]['name'] = 'LOAD_CONST'
                rows.insert(index + 1, ins('RETURN_VALUE'))
            return recode(code, rows)
        return rebuild(module(CHAIN), 'f', change)
    return build


OPAQUE = '''with resource:
    try:
        unknown_action()
    finally:
        if needs_release:
            release_resource()
'''
GLOBAL_CHILD = '''def outer():
    x = 41
    def capture():
        return x
    def middle(values):
        global x
        with resource:
            try:
                unknown_action()
            finally:
                if needs_release:
                    release_resource()
        return (x for item in values)
    return capture, middle
'''
GLOBAL_COMPREHENSION = GLOBAL_CHILD.replace('(x for item in values)', '[x for item in values]')
GLOBAL_LAMBDA = GLOBAL_CHILD.replace('(x for item in values)', 'lambda: x')
SIBLINGS = OPAQUE + '''
def repeated(a, b):
    return a

def repeated(a, b):
    return b
'''


def plain(source):
    return lambda: module(source)


def duplicate_parameters(source, which):
    """R3/K14-2: a code object whose parameter names repeat has no printable signature."""
    def build():
        seen = []
        def change(code):
            seen.append(code)
            return code.replace(co_varnames=('a', 'a')) if len(seen) == which else code
        return rebuild(module(source), 'repeated', change)
    return build


FINALLY = '''def choose(flag):
    try:
        action()
    finally:
        if flag:
            cleanup()
    following()
'''
FINALLY_SIMPLE = '''def choose(flag):
    try:
        action()
    finally:
        cleanup(flag)
    following()
'''
HANDLER = '''def choose(flag):
    try:
        action()
    except ValueError:
        cleanup(flag)
    following()
'''


def cleanup_gap(source, operation='gap', handler=1):
    """R3/K16: an exceptional cleanup or handler call loses its unwind entry or its lasti flag."""
    def build():
        if MINOR < 11:
            return None
        def change(code):
            rows, table = decode(code), table_parse(code.co_exceptiontable)
            for position, (start, end, target, depth, lasti) in enumerate(table):
                if lasti != handler:
                    continue
                calls = [row for row in rows if start <= row['offset'] < end and row['name'] in ('PRECALL', 'CALL')]
                if not calls:
                    continue
                first, last = calls[0]['offset'], calls[-1]['end']
                assert start < first and last < end, (table, first, last)
                middle = [] if operation == 'gap' else [[first, last, target, depth, 0]]
                table[position:position + 1] = [[start, first, target, depth, lasti]] + middle + [[last, end, target, depth, lasti]]
                return code.replace(co_exceptiontable=table_build(table))
            raise AssertionError('no exceptional cleanup call')
        base = module(source)
        assert table_build(table_parse(base.co_consts[0].co_exceptiontable)) == base.co_consts[0].co_exceptiontable
        return rebuild(base, 'choose', change)
    return build


CLASS = '''def outer(x):
    class C:
        y = 0
        y = x
        z = 1
        def f(self):
            return x
    return C
'''


def class_binding(operation):
    """R4/K21: a class-local binding of a name that the class also reads as a closure."""
    def build():
        def change(code):
            assert 'z' in code.co_names and 'x' in code.co_freevars, (code.co_names, code.co_freevars)
            if operation == 'annotate':
                # The annotation-only target w becomes the closure name; no store names it.
                assert 'w' in code.co_consts, code.co_consts
                return code.replace(co_consts=tuple('x' if type(k) is str and k == 'w' else k for k in code.co_consts))
            fresh = code.replace(co_names=tuple('x' if n == 'z' else n for n in code.co_names))
            if operation == 'delete':
                raw = bytearray(fresh.co_code)
                slot = fresh.co_names.index('x')
                rows = [row for row in decode(fresh) if row['name'] == 'STORE_NAME' and row['arg'] == slot]
                assert len(rows) == 1
                # z = 1 becomes: 1 is stored to y and x is deleted; the stack stays balanced.
                raw[rows[0]['offset'] + 1] = fresh.co_names.index('y')
                fresh = fresh.replace(co_code=bytes(raw))
            return fresh
        source = CLASS.replace('z = 1\n', 'z = 1\n        w: int\n') if operation == 'annotate' else CLASS
        return rebuild(module(source), 'C', change)
    return build


# name, builder, objects that must not be structured unless verified (all are checked),
# objects that must be refused, objects that must stay structured (controls).
CASES = [
    ('k12_parallel_xxx', fast_parallel(('x', 'x', 'x')), dict(refused=['f'])),
    ('k12_parallel_xyx', fast_parallel(('x', 'y', 'x')), dict(refused=['f'])),
    ('k12_parallel_yxx', fast_parallel(('y', 'x', 'x')), dict(refused=['f'])),
    ('k12_parallel_distinct', fast_parallel(('x', 'y', 'z')), dict(structured=['f'], minimum=12)),
    ('k12_source_call_true', source_call(True), dict(refused=['f'])),
    ('k12_source_call_int', source_call(7), dict(refused=['f'])),
    ('k12_source_call_bytes', source_call(b'doc'), dict(refused=['f'])),
    ('k12_source_call_none', source_call(None), dict(structured=['f'])),
    ('k12_source_call_doc', source_call('doc'), dict(structured=['f'])),
    ('k13_lambda_doc', lambda_doc('doc'), dict(refused=['<lambda>'])),
    ('k13_lambda_empty_doc', lambda_doc(''), dict(refused=['<lambda>'])),
    ('k13_lambda_none', lambda_doc(None), dict(structured=['<lambda>'])),
    ('k13_lambda_plain_doc', lambda_doc('doc', 'f = lambda a: a\n', 10), dict(refused=['<lambda>'])),
    ('k13_lambda_plain_none', lambda_doc(None, 'f = lambda a: a\n', 10), dict(structured=['<lambda>'])),
    ('k15_while_no_interrupt', backedge(WHILE), dict(refused=['f'])),
    ('k15_for_no_interrupt', backedge(FOR), dict(refused=['f'])),
    ('k15_while_plain', backedge(WHILE, False), dict(structured=['f'])),
    ('k15_for_plain', backedge(FOR, False), dict(structured=['f'])),
    ('k15_compare_clone', compare_bits(WHILE, 1), dict(refused=['f'])),
    ('k15_compare_head', compare_bits(WHILE, 0), dict(refused=['f'])),
    ('k15_compare_single', compare_bits('def f(a, b):\n    return a < b\n', 0), dict(refused=['f'])),
    ('k15_falloff_raw_both', raw_falloff((0, 2)), dict(refused=['f'])),
    ('k15_falloff_raw_cleanup', raw_falloff((0,)), dict(refused=['f'])),
    ('k15_falloff_raw_final', raw_falloff((2,)), dict(refused=['f'])),
    ('k15_falloff_raw_all', raw_falloff((0, 1, 2)), dict(refused=['f'])),
    ('k15_falloff_plain', plain(CHAIN), dict(structured=['f'])),
    ('k14_global_generator', plain(GLOBAL_CHILD), dict(sound_only=True)),
    ('k14_global_comprehension', plain(GLOBAL_COMPREHENSION), dict(sound_only=True)),
    ('k14_global_lambda', plain(GLOBAL_LAMBDA), dict(sound_only=True)),
    ('k14_duplicate_first', duplicate_parameters(SIBLINGS, 1), dict(refused=['repeated'])),
    ('k14_duplicate_second', duplicate_parameters(SIBLINGS, 2), dict(refused=['repeated'])),
    ('k14_duplicate_recovered', duplicate_parameters('def repeated(a, b):\n    return a\n', 1), dict(refused=['repeated'])),
    ('k14_sibling_plain', plain(SIBLINGS), dict(structured=['repeated'])),
    ('k16_cleanup_gap', cleanup_gap(FINALLY), dict(refused=['choose'])),
    ('k16_cleanup_lasti', cleanup_gap(FINALLY, 'lasti'), dict(refused=['choose'])),
    ('k16_cleanup_plain', plain(FINALLY), dict(structured=['choose'], releases=(10, 11, 13))),
    ('k16_simple_gap', cleanup_gap(FINALLY_SIMPLE), dict(refused=['choose'])),
    ('k16_simple_lasti', cleanup_gap(FINALLY_SIMPLE, 'lasti'), dict(refused=['choose'])),
    ('k16_simple_body_gap', cleanup_gap(FINALLY_SIMPLE, 'gap', 0), dict(refused=['choose'])),
    ('k16_simple_plain', plain(FINALLY_SIMPLE), dict(structured=['choose'])),
    ('k16_handler_gap', cleanup_gap(HANDLER), dict(refused=['choose'])),
    ('k16_handler_lasti', cleanup_gap(HANDLER, 'lasti'), dict(refused=['choose'])),
    ('k16_handler_body_gap', cleanup_gap(HANDLER, 'gap', 0), dict(refused=['choose'])),
    ('k16_handler_plain', plain(HANDLER), dict(structured=['choose'])),
    ('k21_class_store', class_binding('store'), dict(refused=['outer.<locals>.C'])),
    ('k21_class_delete', class_binding('delete'), dict(refused=['outer.<locals>.C'])),
    ('k21_class_annotate', class_binding('annotate'), dict(refused=['outer.<locals>.C'])),
    ('k21_class_plain', plain(CLASS), dict(structured=['outer.<locals>.C'], minimum=12)),
]


def write_pyc(path, code):
    path.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code))


def run(driver, pyc, output, *more):
    proc = subprocess.run([str(driver), str(pyc), str(output)] + [str(x) for x in more], capture_output=True,
                          timeout=60, creationflags=NO_WINDOW)
    assert proc.returncode in (0, 2), (pyc.name, proc.returncode, proc.stderr)
    return json.loads(proc.stdout)


def names(code):
    """Qualified names in unit order; 3.10 has no co_qualname."""
    out = []
    def walk(item, prefix, function):
        if prefix is None:
            name = item.co_name
        else:
            name = (prefix + '.<locals>.' if function else prefix + '.') + item.co_name
        out.append(getattr(item, 'co_qualname', name) if prefix is not None else item.co_name)
        for child in item.co_consts:
            if type(child) is types.CodeType:
                walk(child, name if prefix is not None else '', bool(item.co_flags & 1))
    walk(code, None, False)
    return [n[1:] if n.startswith('.') else n for n in out]


def check_case(args, name, build, rules, rows):
    code = build()
    if code is None:
        rows[name] = 'not applicable'
        return
    pyc, output = args.work / (name + '.pyc'), args.work / (name + '.py')
    write_pyc(pyc, code)
    unit = run(args.driver, pyc, output)
    problems = []
    if unit['failed']:
        problems.append('failed objects')
    try:
        compile(output.read_bytes(), '<' + name + '>', 'exec', dont_inherit=True, optimize=0)
    except SyntaxError as exc:
        problems.append('output does not compile: %s' % exc)
    result = oracle.compare_paths(pyc, output, unit=unit)
    verified = sum(o['status'] == 'verified' for o in result.get('code_objects', ()))
    if result['status'] not in ('verified', 'incomplete') or unit['structured'] != verified:
        problems.append('structured without proof: %s %s' % (result['status'], result.get('reason', '')))
    labels = names(code)
    assert len(labels) == len(unit['code_objects']), (name, labels, unit)
    outcome = {}
    for label, row in zip(labels, unit['code_objects']):
        outcome.setdefault(label, []).append(row)
        if row['outcome'] == 'fallback' and not row['reason']:
            problems.append('fallback without a reason: ' + label)
    for label in rules.get('refused', ()):
        if any(row['outcome'] != 'fallback' for row in outcome[label]):
            problems.append('not refused: ' + label)
    if MINOR >= rules.get('minimum', 0) and MINOR in rules.get('releases', (10, 11, 12, 13)):
        for label in rules.get('structured', ()):
            if any(row['outcome'] != 'structured' for row in outcome[label]):
                problems.append('control lost: %s (%s)' % (label, outcome[label][0]['reason']))
    rows[name] = dict(outcomes=[[label, row['outcome'], row['reason']] for label, row in zip(labels, unit['code_objects'])],
                      comparison=result['status'], comparison_reason=result.get('reason', ''), problems=problems)


def check_selection(args, rows):
    """R1/K12-3: a selected function keeps the compiler import context it was credited with."""
    fixture = HERE / 'bindings/src/import_name.py'
    # The fixture root is opaque on some releases; the plain module has a recovered root.
    plain_root = ('import invented_backend as backend\n\ndef imported(value):\n    return backend.transform(value)\n\n'
                  'def safe(value):\n    return value + 1\n')
    for prefix, text in (('k12_selection_', fixture.read_bytes()), ('k12_selection_root_', plain_root)):
        check_selected(args, rows, prefix, module(text, fixture.name))
    if MINOR >= 11:
        for name in ('k12_selection_safe', 'k12_selection_root_safe', 'k12_selection_root_imported'):
            if rows[name]['outcomes'][0][1] != 'structured':
                rows[name]['problems'].append('control lost')


def check_selected(args, rows, prefix, code):
    codes = list(tree(code))
    pyc = args.work / (prefix + 'input.pyc')
    write_pyc(pyc, code)
    for index, item in enumerate(codes[1:], 1):
        name = prefix + item.co_name
        output = args.work / (name + '.py')
        report = run(args.selection, pyc, output, index)
        candidate = compile(output.read_bytes(), '<selection>', 'exec', dont_inherit=True, optimize=0)
        problems, status = [], 'not structured'
        if report['code_objects'][index]['outcome'] == 'structured':
            matches = [c for c in tree(candidate) if c.co_name == item.co_name]
            status = oracle.compare_objects(item, matches[0])['status'] if matches else 'missing'
            if status != 'verified':
                problems.append('selected body is structured without proof: ' + status)
        elif not report['code_objects'][index]['reason']:
            problems.append('fallback without a reason')
        if any(r['outcome'] == 'structured' for i, r in enumerate(report['code_objects']) if i != index):
            problems.append('unrelated body credited')
        rows[name] = dict(outcomes=[[item.co_name, report['code_objects'][index]['outcome'],
                                    report['code_objects'][index]['reason']]], comparison=status, problems=problems)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--selection', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--observe', action='store_true', help='record outcomes without failing')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    rows = {}
    for name, build, rules in CASES:
        check_case(args, name, build, rules, rows)
    check_selection(args, rows)
    (args.work / 'summary.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(), cases=rows), indent=2) + '\n',
                                            encoding='utf-8')
    bad = {name: row['problems'] for name, row in rows.items() if isinstance(row, dict) and row['problems']}
    brief = {name: (row if isinstance(row, str) else [o[1] for o in row['outcomes']]) for name, row in rows.items()}
    print(json.dumps(dict(cases=brief, problems=bad)))
    return 0 if args.observe or not bad else 1


if __name__ == '__main__':
    raise SystemExit(main())

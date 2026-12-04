# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only 2.7 source-spelling controls and hostile bytecode witnesses."""
from __future__ import print_function
import argparse, dis, imp, io, json, marshal, os, struct, subprocess, sys, types
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare_code as oracle

def replace(co, **kw):
    fields = ('argcount', 'nlocals', 'stacksize', 'flags', 'code', 'consts',
              'names', 'varnames', 'filename', 'name', 'firstlineno', 'lnotab',
              'freevars', 'cellvars')
    return types.CodeType(*(kw.get(k, getattr(co, 'co_' + k)) for k in fields))

def instructions(co):
    i = 0
    while i < len(co.co_code):
        at = i; op = ord(co.co_code[i]); i += 1; arg = None
        if op >= dis.HAVE_ARGUMENT:
            arg = ord(co.co_code[i]) + 256 * ord(co.co_code[i + 1]); i += 2
        yield at, dis.opname[op], arg

def mutate(co, at, op, arg):
    data = co.co_code[:at] + chr(dis.opmap[op]) + struct.pack('<H', arg) + co.co_code[at + 3:]
    return replace(co, code=data)

def remap_constants(co, constants, mapping):
    data = bytearray(co.co_code)
    for at, op, arg in instructions(co):
        if op == 'LOAD_CONST': data[at+1:at+3] = struct.pack('<H', mapping[arg])
    return replace(co, code=str(data), consts=tuple(constants))

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True); p.add_argument('--work', required=True)
    a = p.parse_args()
    if not os.path.isdir(a.work): os.makedirs(a.work)
    rows = []
    def run(key, co, refusal=False):
        pyc = os.path.join(a.work, key + '.pyc'); output = os.path.join(a.work, key + '.out.py')
        with open(pyc, 'wb') as f: f.write(imp.get_magic() + struct.pack('<I', 0) + marshal.dumps(co))
        proc = subprocess.Popen([a.driver, pyc, output], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        stdout, stderr = proc.communicate()
        assert proc.returncode in (0, 1, 2), (key, proc.returncode, stderr)
        if proc.returncode == 1:
            assert refusal, (key, stderr)
            rows.append(dict(name=key, refused=True, admission=True)); return
        unit = json.loads(stdout)
        result = oracle.compare_paths(pyc, output, unit=unit)
        assert result['status'] != 'does_not_compile', (key, result)
        assert sum(o['status'] == 'verified' for o in result['code_objects']) == unit['structured'], (key, result)
        if refusal:
            assert not unit['complete'], (key, unit)
            # Every hostile witness changes the root object itself.
            assert unit['code_objects'][0]['outcome'] != 'structured', (key, unit)
        else:
            assert result['status'] == 'verified', (key, unit, result)
        row = dict(name=key, unit=unit, oracle=result)
        with io.open(os.path.join(a.work, key + '.json'), 'w', encoding='utf-8') as f:
            f.write(unicode(json.dumps(row, indent=2)))
        rows.append(dict(name=key, refused=refusal, structured=unit['structured']))
    gap = '\n' * 300
    sources = {
        'none_module': 'x=1\n' + gap + 'y=None\nz=(2,3)\n',
        'none_class': 'class C:\n x=1\n' + gap + ' y=None\n z=(2,3)\n',
        'none_function': 'def f():\n x=1\n' + gap + ' y=None\n return x,y\n',
        'none_exec_scope': 'def f(s):\n exec s\n x=1\n' + gap + ' y=None\n return y\n',
        'printing': 'def f(a,b,d,s,g,l):\n print\n print a,b\n print a,b,\n print >>d\n print >>d,a,b\n print >>d,a,b,\n exec s\n exec s in g\n exec s in g,l\n return `a`,a<>b\n',
        'futures': 'u"module"\nfrom __future__ import division,absolute_import,print_function,unicode_literals\ndef f(a,b):\n b"function"\n print(a,b)\n return a/b,b"bytes",u"text",-9223372036854775809L,-0.0,2j\n',
        'docstring_types': 'b"module bytes"\ndef f():\n u"function unicode"\n return 1\nclass C:\n u"class unicode"\n value=2\n',
        'future_class': 'from __future__ import unicode_literals\nclass C:\n u"class unicode"\n value=2\n',
        'slices_displays': 'def f(a,i,j,k,v,fn,g):\n a[:]=v\n a[i:]=v\n a[:j]=v\n a[i:j]=v\n del a[:]\n del a[i:]\n del a[:j]\n del a[i:j]\n a[i:j]+=v\n a[::k]+=v\n return a[:],a[i:],a[:j],a[i:j],a[i:j:k],{fn():g()}, {i,j}\n',
        'fold_integer': 'def f():\n x=6*7\n y=18+5\n z=31-1\n return x,y,z\n',
        'fold_nested': 'def f():\n x=(6*7)*2\n y=2**16-20\n return x,y\n',
        'fold_long': 'def f():\n x=1<<64\n y=1<<64\n z=1L<<128L\n return x,y,z\n',
        'fold_string': 'def f():\n x="="*20\n y="="*20\n return x,y\n',
        'fold_unicode': 'from __future__ import unicode_literals\ndef f():\n x=u"ab"*8\n return x\n',
        'fold_complex': 'def f():\n a=1+2j\n b=3.0-4j\n c=5j+6\n return a,b,c\n',
        'fold_complex_zero': 'def f():\n a=1+0j\n b=1-0j\n return a,b\n',
        'fold_shift_edge': 'x=1<<1024\n',
        'repeat_runtime_edge': 'x="a"*21\n',
        'fold_pool_edge': ''.join('a%d=%d\n' % (i, 1000+i) for i in range(252)) + 'x=6*7\n',
    }
    for key, source in sorted(sources.items()): run(key, compile(source, key, 'exec', 0, True))
    assert len(compile(sources['fold_pool_edge'], 'pool-boundary', 'exec', 0, True).co_consts) == 256
    base = compile(sources['none_module'], 'hostile', 'exec', 0, True)
    at = next(i for i, op, arg in instructions(base) if op == 'LOAD_NAME' and base.co_names[arg] == 'None')
    slot = base.co_names.index('None')
    run('none_wrong_scope', mutate(base, at, 'LOAD_GLOBAL', slot), True)
    run('none_optimized_history', replace(base, lnotab=''), True)
    run('none_false_constant', mutate(base, at, 'LOAD_CONST', base.co_consts.index(None)), True)
    store = next(i for i, op, arg in instructions(base) if op == 'STORE_NAME')
    run('none_reserved_store', mutate(base, store, 'STORE_NAME', slot), True)
    run('none_bad_operand', mutate(base, at, 'LOAD_NAME', len(base.co_names)), True)
    co = compile('a=3\nx=(1,2)\n', 'tuple-history-hostile', 'exec', 0, True)
    run('unoptimized_folded_tuple', replace(co, lnotab='\x00\xff'), True)
    folded = compile('x=6*7\n', 'fold-hostile', 'exec', 0, True)
    constants = list(folded.co_consts); constants[constants.index(42)] = 43
    run('fold_wrong_result', replace(folded, consts=tuple(constants)), True)
    constants = tuple(long(x) if type(x) is int and x == 6 else x for x in folded.co_consts)
    run('fold_operand_type', replace(folded, consts=constants), True)
    run('fold_stack_depth', replace(folded, stacksize=folded.co_stacksize + 1), True)
    run('fold_missing_pool', replace(folded, consts=folded.co_consts + ('unused witness',)), True)
    co = compile('x=1+2j\n', 'complex-hostile', 'exec', 0, True)
    run('fold_complex_bits', replace(co, consts=tuple(1+3j if x == 1+2j else x for x in co.co_consts)), True)
    co = compile('x=1-0j\n', 'complex-zero-hostile', 'exec', 0, True)
    run('fold_complex_zero_bits', replace(co, consts=tuple(complex(1.0, -0.0) if x == 1+0j else x for x in co.co_consts)), True)
    run('fold_complex_leaf_zero', replace(co, consts=tuple(complex(-0.0, 0.0) if x == 0j else x for x in co.co_consts)), True)
    # These typed pools explain an arithmetic result, but the result is a
    # compiler token. Printing its name/level cannot emit that arithmetic.
    co = compile('fn(aa=3)\n', 'keyword-token-hostile', 'exec', 0, True)
    assert co.co_consts == ('aa', 3, None)
    run('fold_keyword_token', remap_constants(co, ('a', 2, 3, None, 'aa'), {0:4, 1:2, 2:3}), True)
    co = compile('from .target import value\n', 'import-token-hostile', 'exec', 0, True)
    assert co.co_consts == (1, ('value',), None)
    run('fold_import_token', remap_constants(co, (2, 1, ('value',), None, 1), {0:4, 1:2, 2:3}), True)
    co = compile('class AA:\n pass\n', 'class-token-hostile', 'exec', 0, True)
    assert len(co.co_consts) == 4 and co.co_consts[0] == 'AA' and co.co_consts[2:] == (None, ())
    run('fold_class_token', remap_constants(co, ('a', 2, co.co_consts[1], None, 'AA', ()), {0:4, 1:2, 2:3, 3:5}), True)
    co = compile("'aa'\n", 'docstring-token-hostile', 'exec', 0, True)
    assert co.co_consts == ('aa', None)
    co = remap_constants(co, ('a', 2, None, 'aa'), {0:3, 1:2})
    run('fold_docstring_token', replace(co, stacksize=2), True)
    co = compile('from .target import value\n', 'import-type-hostile', 'exec', 0, True)
    run('import_long_token', replace(co, consts=(1L,) + co.co_consts[1:]), True)
    co = compile('class AA:\n pass\n', 'class-type-hostile', 'exec', 0, True)
    run('class_unicode_token', replace(co, consts=(u'AA',) + co.co_consts[1:]), True)
    co = compile('x="a"*20\n', 'repeat-hostile', 'exec', 0, True)
    run('fold_repeat_limit', replace(co, consts=tuple(21 if x == 20 else 'a'*21 if x == 'a'*20 else x for x in co.co_consts)), True)
    for key, source in (
            ('fold_shift_limit', 'x=1<<1025\n'),
            ('fold_pool_limit', sources['fold_pool_edge'] + 'extra=2001\n'),
            ('fold_overflow', 'x=9223372036854775807L*2\n')):
        run(key, compile(source, key, 'exec', 0, True), True)
    print(json.dumps(dict(controls=len(sources), counterexamples=19, boundary_refusals=4, cases=rows,
                          policy='compile, marshal, decode, strict comparison only')))
if __name__ == '__main__': main()

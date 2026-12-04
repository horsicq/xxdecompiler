# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Bounded one-fact mutations of K53 compiler data, never executed."""
import argparse, collections, dis, importlib.util, json, marshal, opcode, subprocess, sys, types, textwrap
from pathlib import Path
T = Path(__file__).resolve().parent
sys.path.insert(0, str(T))
import compare_code as oracle
import test_proof_gaps as bc
from test_k53 import function, swap_constants, swap_names
MINOR = sys.version_info[1]

def well_formed(c):
    """Independent normal-edge stack check, including exception handler seeds."""
    rows = bc.decode(c)
    depths, todo = {}, [(0, 0)]
    if MINOR >= 11:
        offsets = {r['offset']: i for i, r in enumerate(rows)}
        for start, end, target, depth, lasti in bc.table_parse(c.co_exceptiontable):
            if target not in offsets: return False
            todo.append((offsets[target], depth + 1 + lasti))
    while todo:
        i, depth = todo.pop()
        if i >= len(rows): return False
        if i in depths:
            if depths[i] != depth: return False
            continue
        depths[i] = depth
        r = rows[i]; op = opcode.opmap[r['name']]
        if r['name'] in ('RETURN_VALUE', 'RETURN_CONST', 'RAISE_VARARGS', 'RERAISE'):
            continue
        edges = [(i+1, False)]
        if r['target'] is not None:
            edges = [(r['target'], True)]
            if 'IF_' in r['name'] or r['name'].startswith('SETUP_') or r['name'] in ('FOR_ITER', 'SEND', 'JUMP_IF_NOT_EXC_MATCH'):
                edges.append((i+1, False))
        for target, jump in edges:
            try: effect = dis.stack_effect(op, r['arg'] if op >= dis.HAVE_ARGUMENT else None, jump=jump)
            except ValueError: return False
            value = depth + effect
            if value < 0 or value > c.co_stacksize: return False
            todo.append((target, value))
    return True

def mutants(c):
    rows = bc.decode(c)
    # Keep offsets and tables unchanged whenever the encoding has the same size.
    def recode(rs):
        raw = bc.assemble(rs)
        if len(raw) != len(c.co_code): return None
        return c.replace(co_code=raw)
    for i, r in enumerate(rows):
        op = opcode.opmap[r['name']]
        if r['target'] is not None:
            for dest in sorted({r['target']-1, r['target']+1, i+1, len(rows)-2}):
                if 0 <= dest < len(rows) and dest != r['target']:
                    absolute = MINOR == 10 and opcode.opmap[r['name']] in dis.hasjabs
                    if not absolute and (dest > i if 'BACKWARD' in r['name'] else dest < i+1):
                        continue
                    rs = [dict(x) for x in rows]; rs[i]['target'] = dest
                    try: changed = recode(rs)
                    except (AssertionError, ValueError): continue
                    if changed is not None: yield 'target_%d_%d' % (i,dest), changed
        newargs = []
        if op in dis.haslocal and c.co_nlocals:
            newargs = [(r['arg']+1) % c.co_nlocals]
        elif op in dis.hasconst and c.co_consts:
            newargs = [(r['arg']+1) % len(c.co_consts)]
        elif r['name'] in ('IS_OP', 'CONTAINS_OP'):
            newargs = [1-r['arg']]
        elif r['name'] == 'COMPARE_OP':
            newargs = [(r['arg'] ^ (16 if MINOR >= 13 else 0))] if MINOR >= 13 else [(r['arg']+1) % 6]
        for arg in newargs:
            if arg == r['arg']: continue
            rs = [dict(x) for x in rows]; rs[i]['arg'] = arg
            changed = recode(rs)
            if changed is not None: yield 'operand_%d_%d' % (i,arg), changed
        names = []
        if r['name'].startswith('POP_JUMP'):
            if 'FALSE' in r['name']: names = [r['name'].replace('FALSE','TRUE')]
            elif 'TRUE' in r['name']: names = [r['name'].replace('TRUE','FALSE')]
        if r['name'] == 'JUMP_BACKWARD': names = ['JUMP_BACKWARD_NO_INTERRUPT']
        if r['name'] == 'LOAD_FAST' and MINOR >= 12: names = ['LOAD_FAST_CHECK']
        for name in names:
            if name in opcode.opmap:
                rs = [dict(x) for x in rows]; rs[i]['name'] = name
                changed = recode(rs)
                if changed is not None: yield 'opcode_%d_%s' % (i,name), changed
    yield 'no_lines', c.replace(co_linetable=bc.no_lines(len(c.co_code)))
    yield 'stack_extra', c.replace(co_stacksize=c.co_stacksize+1)
    yield 'unused_constant', c.replace(co_consts=c.co_consts+('R4 unused',))
    for flag in (1, 2, 0x1000000):
        yield 'flag_%x' % flag, c.replace(co_flags=c.co_flags ^ flag)
    for i in range(1,len(c.co_consts)-1):
        if type(c.co_consts[i]) is not types.CodeType and type(c.co_consts[i+1]) is not types.CodeType:
            yield 'table_%d' % i, swap_constants(c,i,i+1)
    for i in range(len(c.co_names)-1):
        yield 'names_%d' % i, swap_names(c, c.co_names[i], c.co_names[i+1])
    if MINOR >= 12 and not c.co_exceptiontable:
        for i,r in enumerate(rows):
            if r['name'] != 'RETURN_CONST': continue
            rs = [dict(x) for x in rows]
            rs[i:i+1] = [bc.ins('LOAD_CONST',r['arg']),bc.ins('RETURN_VALUE')]
            for j,x in enumerate(rs):
                if x['target'] is not None and x['target']>i: x['target']+=1
            yield 'raw_return_%d'%i, bc.recode(c,rs)
    if MINOR >= 11 and c.co_exceptiontable:
        entries = bc.table_parse(c.co_exceptiontable)
        for i,entry in enumerate(entries):
            inside = [r for r in rows if entry[0] <= r['offset'] < entry[1]]
            if len(inside) > 1:
                for field, value in ((0, inside[1]['offset']), (1, inside[-1]['offset'])):
                    es = [list(x) for x in entries]
                    es[i][field] = value
                    yield 'exception_%d_boundary_%d'%(i,field), c.replace(co_exceptiontable=bc.table_build(es))
            for field in (3,4):
                es = [list(x) for x in entries]
                es[i][field] = entry[field]+1 if field==3 else 1-entry[field]
                yield 'exception_%d_%d'%(i,field), c.replace(co_exceptiontable=bc.table_build(es))


def insert(c,index,extra):
    rows=bc.decode(c)
    rows[index:index]=extra
    for r in rows:
        if r['target'] is not None and r['target']>=index:r['target']+=len(extra)
    return bc.recode(c,rows)

def targeted_cases():
    seed=bc.module('def f(a,b,c,d):\n if a < b and b and not c:\n  return 1\n return 2\n')
    def double_not(c):
        rows=bc.decode(c);at=max(i for i,r in enumerate(rows) if r['name'].startswith('POP_JUMP'))
        return insert(c,at,[bc.ins('UNARY_NOT')])
    yield 'last_unary_not',bc.rebuild(seed,'f',double_not)
    for leaf in ('IS_OP','CONTAINS_OP'):
        def extra_bool(c,leaf=leaf):
            rows=bc.decode(c);at=max(i for i,r in enumerate(rows) if r['name'].startswith('POP_JUMP'))
            extra=[bc.ins('LOAD_FAST',3),bc.ins(leaf,0)]
            # Keep the original TO_BOOL to test the preceding-opcode shortcut.
            if rows[at-1]['name']=='TO_BOOL':at-=1
            return insert(c,at,extra)
        yield 'last_'+leaf.lower(),bc.rebuild(seed,'f',extra_bool)
    src='def f(a,b,c,d):\n if a < b < c:\n  return d\n return b\n'
    seed=bc.module(src)
    def unary_compare(c):
        rows=bc.decode(c);at=next(i for i,r in enumerate(rows) if r['name'].startswith('POP_JUMP'))
        return insert(c,at,[bc.ins('UNARY_NOT')])
    yield 'chain_unary_not',bc.rebuild(seed,'f',unary_compare)
    seed=bc.module('def f(a,b,c,d):\n sink(a,b if c else d)\n')
    if sys.version_info[:2]>=(3,12):
        def raw_nones(c):
            rows=bc.decode(c);mapping={};new=[]
            for i,r in enumerate(rows):
                mapping[i]=len(new)
                new.extend([bc.ins('LOAD_CONST',r['arg']),bc.ins('RETURN_VALUE')] if r['name']=='RETURN_CONST' else [dict(r)])
            for r in new:
                if r['target'] is not None:r['target']=mapping[r['target']]
            return bc.recode(c,new)
        yield 'tail_both_raw_nones',bc.rebuild(seed,'f',raw_nones)


SHAPES={
'while': 'while a and b:\n if c:\n  sink(a)\n else:\n  sink(b)\nreturn d\n',
'loop_value':'for v in a:\n if not v:\n  continue\n x=b if c else d\n sink(x)\nreturn a\n',
'last_not':'if a and b and not c:\n sink(d)\nreturn a\n',
'chain':'if a < b < c:\n return d\nreturn b\n',
'tail':'sink(a,b if c else d)\n',
'with':'"doc"\nwith a as x:\n sink("body",x)\nreturn "end"\n',
'handler':'"doc"\ntry:\n sink(a)\nexcept ValueError as x:\n sink("body",x)\n return False\nreturn "end"\n',
'try_else':'for v in a:\n try:\n  x=b(v)\n except ValueError:\n  continue\n else:\n  sink("body",x)\nreturn d\n',
'probe':'return sink({**a}, (b if c else d if a else c)+d)\n',
}
def sources(body):
    f='def f(a,b,c,d,sink):\n'+textwrap.indent(body,' ')
    yield 'plain',f
    yield 'child','def outer():\n'+textwrap.indent(f+'return f\n',' ')
    yield 'detached','with guard:\n try:\n  setup()\n finally:\n  cleanup()\n'+f
    if not body.startswith('"doc"'):
        # A reachable protected statement after the shape forces open-span admission.
        # Returns within the shape are kept inside an outer if so the tail stays reachable.
        yield 'open_before','def f(a,b,c,d,sink):\n if d:\n'+textwrap.indent(body,'  ')+' try:\n  sink(a)\n except ValueError:\n  sink(b)\n return d\n'
        yield 'protected','def f(a,b,c,d,sink):\n try:\n'+textwrap.indent(body,'  ')+' except ValueError:\n  sink(b)\n return d\n'


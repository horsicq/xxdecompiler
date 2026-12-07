# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only legacy lexical-cell and empty-suite proofs, with one-fact refusals."""
import argparse
import json
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_k40_legacy as support

HERE = Path(__file__).resolve().parent

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--baseline', action='store_true')
    parser.add_argument('--no-snapshots', action='store_true')
    parser.add_argument('--update-snapshots', action='store_true', help='write the k57 fixture snapshots (I12)')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows = []

    def check(label, root, children=(), refused=(), complete=False, opaque=()):
        pyc, output = args.work/(label+'.pyc'), args.work/(label+'.py')
        support.write_pyc(pyc, root)
        unit = support.run(args.driver, pyc, output)
        try:
            result = support.verdict(root, unit, output)
        except SyntaxError as exc:
            result = dict(status='does_not_compile',reason=str(exc),code_objects=[])
        row = dict(case=label, unit=unit, comparison=result)
        rows.append(row)
        (args.work/'results.json').write_text(json.dumps(rows, indent=2)+'\n')
        assert result['status'] in ('verified', 'incomplete'), row
        assert sum(o['status']=='verified' for o in result['code_objects']) == unit['structured'], row
        for name in children:
            matches = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == name]
            assert matches and all(o['outcome'] == ('fallback' if args.baseline else 'structured') for o in matches), row
        for name in refused:
            child = support.entry(unit, name)
            assert child['outcome'] in ('fallback', 'failed') and child['reason'], row
        # I12: an opaque-parent case must keep its parent a fallback, or it no
        # longer tests the opaque presentation path.
        for name in opaque:
            matches = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == name]
            assert matches and all(o['outcome'] in ('fallback', 'failed') for o in matches), (label, name, row)
        if complete and not args.baseline:
            assert unit['complete'] and result['status']=='verified', row
        return output

    for path in sorted((HERE/'k57/sources').glob('*.py')) + sorted((HERE/'k57/opaque_pending').glob('*.py')):
        root = compile(path.read_bytes(), str(path), 'exec', dont_inherit=True, optimize=0)
        children = (('parameter_child', 'pair_child', 'leaf') if path.stem in ('opaque_closures', 'opaque_pending_closures')
                    else ('<genexpr>',) if path.stem in ('opaque_generators', 'opaque_pending_generators') else ())
        # I12: the *_pending fixtures keep their parents fallbacks (pending exit changed in the finally suite).
        opaque = (('parameter_cell', 'assigned_cells', 'nested_cells', 'middle') if path.stem=='opaque_pending_closures'
                  else ('generator_parent', 'plain_generator_parent') if path.stem=='opaque_pending_generators' else ())
        output = check(path.stem, root, children=children, complete=path.stem=='empty_arms', opaque=opaque)
        snapshot = HERE/'k57/expected'/tag/path.name
        if args.update_snapshots and not args.baseline:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        if not args.baseline and not args.no_snapshots:
            assert output.read_bytes() == snapshot.read_bytes(), (tag, path)

    root = support.module('def outer(value,other,gate):\n'
        '    if gate:\n        use(other)\n'
        '    def inner(delta=1):\n        return value+other+delta\n'
        '    try:\n        yield inner\n    finally:\n        if use(value):\n            return\n')
    outer = support.child(root, 'outer')
    inner = support.child(outer, 'inner')
    check('closure-control', root, children=('inner',), opaque=('outer',))
    original = support.decode(outer)
    load = next(i for i, r in enumerate(original) if r[0]=='LOAD_CLOSURE')
    build = next(i for i in range(load, len(original)) if original[i][0]=='BUILD_TUPLE')
    make = next(i for i in range(build, len(original)) if original[i][0]=='MAKE_FUNCTION')
    for label in ('value-load', 'tuple-list', 'tuple-short', 'tuple-long', 'missing-closure-flag',
                  'extra-function-flag', 'swapped-capture', 'interior-entry', 'wrong-qualname'):
        changed = [list(r) for r in original]
        extra = {}
        if label=='value-load': changed[load][0]='LOAD_DEREF'
        elif label=='tuple-list': changed[build][0]='BUILD_LIST'
        elif label=='tuple-short': changed[build][1]-=1
        elif label=='tuple-long': changed[build][1]+=1
        elif label=='missing-closure-flag': changed[make][1]&=~8
        elif label=='extra-function-flag': changed[make][1]|=16
        elif label=='swapped-capture': changed[load][1]=changed[load+1][1]
        elif label=='interior-entry':
            branch=next(i for i,r in enumerate(changed) if r[0]=='POP_JUMP_IF_FALSE')
            changed[branch][2]=build
        elif label=='wrong-qualname':
            extra['co_consts']=outer.co_consts+('wrong.creation.name',)
            changed[make-1][1]=len(outer.co_consts)
        edited = support.recode(outer, changed, **extra)
        check('closure-'+label, support.with_child(root,'outer',edited), refused=('inner',), opaque=('outer',))
    for label, fields in (
            ('extra-stack', dict(co_stacksize=inner.co_stacksize+1)),
            ('unused-constant', dict(co_consts=inner.co_consts+('unused',))),
            ('unused-name', dict(co_names=inner.co_names+('unused_name',))),
            ('unused-local', dict(co_nlocals=inner.co_nlocals+1, co_varnames=inner.co_varnames+('unused_local',))),
            ('extra-code-flag', dict(co_flags=inner.co_flags|0x1000)),
            ('freevar-name', dict(co_freevars=tuple('changed_free' if i==0 else v for i,v in enumerate(inner.co_freevars))))):
        edited = support.with_child(outer,'inner',support.changed(inner,**fields))
        check('child-'+label,support.with_child(root,'outer',edited),refused=('inner',),opaque=('outer',))
    for reserved in ('__debug__','while','None','True','False','async'):
        at=0 if reserved<inner.co_freevars[1] else 1
        old_name=inner.co_freevars[at]
        freevars=tuple(reserved if name==old_name else name for name in inner.co_freevars)
        cells=tuple(reserved if name==old_name else name for name in outer.co_cellvars)
        edited=support.with_child(outer,'inner',support.changed(inner,co_freevars=freevars))
        edited=support.changed(edited,co_cellvars=cells)
        check('reserved-capture-'+reserved,support.with_child(root,'outer',edited),refused=('inner',),opaque=('outer',))
    edited=support.with_child(outer,'inner',support.changed(inner,co_freevars=tuple(reversed(inner.co_freevars))))
    edited=support.changed(edited,co_cellvars=tuple(reversed(outer.co_cellvars)))
    check('capture-interface-order',support.with_child(root,'outer',edited),refused=('inner',),opaque=('outer',))

    # Parent metadata is explicitly uncredited. The class's raw capture must
    # still prove the implicit __class__ cell for a detached method.
    klass = support.module('class Container:\n    def method_child(self):\n        return super().method_child()\n')
    container = support.child(klass,'Container')
    opaque = support.changed(container,co_stacksize=container.co_stacksize+1)
    check('opaque-class-cell',support.with_child(klass,'Container',opaque),children=('method_child',))
    method = support.child(opaque,'method_child')
    edited = support.with_child(opaque,'method_child',support.changed(method,co_freevars=('other_class',)))
    check('opaque-class-wrong-capture',support.with_child(klass,'Container',edited),refused=('method_child',))
    shifted = support.with_child(outer,'inner',support.changed(inner,co_firstlineno=inner.co_firstlineno+8))
    check('closure-shifted-first-line',support.with_child(root,'outer',shifted),children=('inner',),opaque=('outer',))
    for count in (254,255):
        parameters=','.join(['value']+['p%d'%i for i in range(count-1)])
        bounded=support.module('def outer('+parameters+'):\n'
            '    def inner():\n        return value\n'
            '    try:\n        yield inner\n    finally:\n        if consume(value):\n            return\n')
        parent=support.child(bounded,'outer')
        assert parent.co_nlocals+len(parent.co_cellvars)+len(parent.co_freevars)==count+2
        check('cell-cap-'+str(count+2),bounded,children=('inner',) if count==254 else (),
              refused=('inner',) if count==255 else (),opaque=('outer',))
    for count in (1000,1024):
        bounded=support.module('def outer(value):\n'+('    consume(value)\n'*count)+
            '    def inner():\n        return value\n'
            '    try:\n        yield inner\n    finally:\n        if consume(value):\n            return\n')
        check('parent-operation-cap-'+str(count),bounded,children=('inner',) if count==1000 else (),
              refused=('inner',) if count==1024 else (),opaque=('outer',))

    # R1's pending protected admission must not be inherited through this new
    # opaque-parent path. The alias changes only co_code, preserving widths,
    # destinations, flags, stack size, tables and line metadata.
    protected_body=('    try:\n        work(flag if flag else value)\n'
        '    except:\n        work(1)\n    else:\n        work(2)\n    return flag\n')
    plain=support.module('def protected_control(value,work,flag):\n'+protected_body)
    check('protected-compiler-control',plain)
    assert rows[-1]['unit']['complete'], rows[-1]
    direct=support.module('def outer(value):\n    def protected_child(work,flag):\n'+
        ''.join('    '+line+'\n' for line in protected_body.splitlines())+
        '    try:\n        yield protected_child\n    finally:\n        if consume(value):\n            return\n')
    parent=support.child(direct,'outer')
    protected=support.child(parent,'protected_child')
    changed=support.decode(protected)
    jump=next(i for i,r in enumerate(changed) if r[0]=='JUMP_FORWARD')
    changed[jump][0]='JUMP_ABSOLUTE'
    edited=support.changed(protected,co_code=support.assemble(changed))
    assert len(edited.co_code)==len(protected.co_code) and edited.co_lnotab==protected.co_lnotab
    check('protected-direct-absolute-alias',support.with_child(direct,'outer',support.with_child(parent,'protected_child',edited)),refused=('protected_child',))
    check('protected-direct-withheld',direct,refused=('protected_child',),opaque=('outer',))
    inherited=support.module('def outer(value):\n    def middle():\n'
        '        def protected_child(work,flag,value):\n'+
        ''.join('        '+line+'\n' for line in protected_body.splitlines())+
        '        return value,protected_child\n'
        '    try:\n        yield middle\n    finally:\n        if consume(value):\n            return\n')
    check('protected-descendant-withheld',inherited,refused=('protected_child',),opaque=('outer',))
    parent=support.child(inherited,'outer');middle=support.child(parent,'middle')
    protected=support.child(middle,'protected_child');changed=support.decode(protected)
    jump=next(i for i,r in enumerate(changed) if r[0]=='JUMP_FORWARD');changed[jump][0]='JUMP_ABSOLUTE'
    edited=support.changed(protected,co_code=support.assemble(changed))
    assert len(edited.co_code)==len(protected.co_code) and edited.co_lnotab==protected.co_lnotab
    replacement=support.with_child(parent,'middle',support.with_child(middle,'protected_child',edited))
    check('protected-descendant-absolute-alias',support.with_child(inherited,'outer',replacement),refused=('protected_child',))
    ordinary=support.module('def owner(flag,value):\n    if flag:\n        pass\n'
        '    else:\n        value=change(value)\n'
        '    def child(delta):\n        return value+delta\n    return child\n')
    check('empty-owner-ordinary-child',ordinary,complete=True)
    protected_owner=support.module('def owner(flag,value):\n    if flag:\n        pass\n'
        '    else:\n        value=change(value)\n'
        '    def protected_child(work,flag):\n'+
        ''.join('    '+line+'\n' for line in protected_body.splitlines())+'    return protected_child\n')
    parent=support.child(protected_owner,'owner');protected=support.child(parent,'protected_child')
    changed=support.decode(protected);jump=next(i for i,r in enumerate(changed) if r[0]=='JUMP_FORWARD')
    changed[jump][0]='JUMP_ABSOLUTE';edited=support.changed(protected,co_code=support.assemble(changed))
    assert len(edited.co_code)==len(protected.co_code) and edited.co_lnotab==protected.co_lnotab
    check('empty-owner-protected-alias',support.with_child(protected_owner,'owner',support.with_child(parent,'protected_child',edited)),refused=('owner','protected_child'))
    check('empty-owner-protected-withheld',protected_owner,refused=('owner','protected_child'))

    generator = support.module('def outer(items):\n    expression=(item*2 for item in items if item)\n'
        '    try:\n        yield expression\n    finally:\n        if consume(items):\n            return\n')
    parent = support.child(generator,'outer')
    gen = support.child(parent,'<genexpr>')
    check('generator-control',generator,children=('<genexpr>',),opaque=('outer',))
    original_gen = support.decode(gen)
    for label in ('extra-stack','unused-constant','extra-code-flag','nested-flag','literal-filter'):
        if label=='extra-stack': edited=support.changed(gen,co_stacksize=gen.co_stacksize+1)
        elif label=='unused-constant': edited=support.changed(gen,co_consts=gen.co_consts+('unused',))
        elif label=='extra-code-flag': edited=support.changed(gen,co_flags=gen.co_flags|0x1000)
        elif label=='nested-flag': edited=support.changed(gen,co_flags=gen.co_flags^0x10)
        else:
            changed=[list(r) for r in original_gen]
            branch=next(i for i,r in enumerate(changed) if r[0]=='POP_JUMP_IF_FALSE')
            changed[branch-1]=['LOAD_CONST',len(gen.co_consts),None]
            edited=support.recode(gen,changed,co_consts=gen.co_consts+(True,))
        check('generator-'+label,support.with_child(generator,'outer',support.with_child(parent,'<genexpr>',edited)),refused=('<genexpr>',),opaque=('outer',))
    for label in ('closure-flag','defaults-flag','qualname'):
        changed=support.decode(parent)
        make=next(i for i,r in enumerate(changed) if r[0]=='MAKE_FUNCTION')
        extra={}
        if label=='closure-flag':changed[make][1]=8
        elif label=='defaults-flag':changed[make][1]=1
        else:
            changed[make-1][1]=len(parent.co_consts)
            extra['co_consts']=parent.co_consts+('wrong.generator.site',)
        check('generator-site-'+label,support.with_child(generator,'outer',support.recode(parent,changed,**extra)),refused=('<genexpr>',))
    free_generator=support.module('def outer(value,items):\n    expression=(value+item for item in items if item)\n'
        '    try:\n        yield expression\n    finally:\n        if consume(value):\n            return\n')
    parent=support.child(free_generator,'outer')
    for bit in (1,2,4):
        changed=support.decode(parent)
        make=next(i for i,r in enumerate(changed) if r[0]=='MAKE_FUNCTION')
        assert changed[make][1]==8,changed
        changed[make][1]|=bit
        check('generator-capture-extra-payload-'+str(bit),support.with_child(free_generator,'outer',support.recode(parent,changed)),refused=('<genexpr>',))

    empty = support.module('def f(flag,value):\n    if flag:\n        pass\n    else:\n        value=change(value)\n    return value\n')
    f = support.child(empty,'f')
    check('empty-control',empty,complete=True)
    original = support.decode(f)
    branch=next(i for i,r in enumerate(original) if r[0]=='POP_JUMP_IF_FALSE')
    forward=branch+1
    assert original[forward][0]=='JUMP_FORWARD', original
    for label in ('absolute-forward-alias','literal-test','retained-test','interior-join'):
        changed=[list(r) for r in original]
        extra={}
        if label=='absolute-forward-alias':changed[forward][0]='JUMP_ABSOLUTE'
        elif label=='literal-test':
            changed[branch-1]=['LOAD_CONST',len(f.co_consts),None]
            extra['co_consts']=f.co_consts+(True,)
        elif label=='retained-test':changed[branch][0]='JUMP_IF_FALSE_OR_POP'
        else:changed[forward][2]-=1
        check('empty-'+label,support.with_child(empty,'f',support.recode(f,changed,**extra)),refused=('f',))
    print(json.dumps(dict(release=tag,cases=len(rows),baseline=args.baseline,zero_mismatches=True)))

if __name__=='__main__':
    main()

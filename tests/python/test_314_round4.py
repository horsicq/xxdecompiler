# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only top-loop, detached binding and hidden-child position proofs."""
import argparse
import dis
import json
from pathlib import Path
import subprocess
import sys
import types
sys.path.insert(0, str(Path(__file__).parent))
import compare_code as oracle
import test_314_round2 as h


def tree(code, position=()):
    yield position, code
    children = [v for v in code.co_consts if type(v) is types.CodeType]
    for i, child in enumerate(children):
        yield from tree(child, position + (i,))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--refresh', action='store_true')
    p.add_argument('--baseline', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    root = Path(__file__).parent/'py314d'
    rows = []

    def run(name, payload):
        pyc = a.work/(name+'.pyc')
        out = a.work/(name+'.py')
        pyc.write_bytes(payload)
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(out)],
            capture_output=True, timeout=60, creationflags=subprocess.CREATE_NO_WINDOW)
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        result = oracle.compare_paths(pyc, out, unit=unit)
        (a.work/(name+'.unit.json')).write_text(json.dumps(unit, indent=2)+'\n')
        (a.work/(name+'.compare.json')).write_text(json.dumps(result, indent=2)+'\n')
        assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
        assert sum(o['status'] == 'verified' for o in result['code_objects']) == unit['structured'], (name, unit, result)
        return unit, result

    for path in sorted((root/'fixtures').glob('*.py')):
        code = compile(path.read_bytes(), path.name, 'exec', dont_inherit=True)
        unit, result = run(path.stem, h.pyc_bytes(code))
        if not a.baseline:
            if path.stem.startswith('while_') or path.stem in ('for_returns', 'explicit_annotate'):
                assert unit['complete'], (path.name, unit)
            else:
                assert unit['structured'] >= 1, (path.name, unit)
            expected = root/'expected'/path.name
            if a.refresh:
                expected.parent.mkdir(parents=True, exist_ok=True)
                expected.write_bytes((a.work/path.name).read_bytes())
            else:
                assert expected.read_bytes() == (a.work/path.name).read_bytes(), path.name
            if path.stem == 'annotation_fallback_body':
                assert next(o for o in unit['code_objects'] if o['qualified_name'] == '__annotate__')['outcome'] == 'structured', unit
                assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'annotated')['outcome'] == 'fallback', unit
            if path.stem == 'closure_context':
                assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'outer.<locals>.child')['outcome'] == 'structured', unit
            if path.stem == 'import_context':
                assert all(o['outcome'] == 'structured' for o in unit['code_objects'] if o['qualified_name'] in ('angle', 'measure')), unit
            if path.stem == 'sibling_context':
                assert sum(o['outcome'] == 'structured' for o in unit['code_objects'] if o['qualified_name'] == 'sibling') == 2, unit
            if path.stem in ('annotation_positions', 'generic_positions', 'annotation_global'):
                original = dict(tree(code))
                candidate = dict(tree(compile((a.work/path.name).read_bytes(), '<out>', 'exec', dont_inherit=True)))
                # The same ordinal policy as the independent common scorer.
                # Compare each recovered body strictly, with no identity relaxation.
                checked = 0
                for position, body in original.items():
                    if body.co_name in (('left', 'right') if path.stem == 'annotation_positions' else ('uses_global', 'later') if path.stem == 'annotation_global' else ('after',)):
                        assert position in candidate and candidate[position].co_qualname == body.co_qualname
                        assert oracle.compare_objects(body, candidate[position])['status'] == 'verified'
                        checked += 1
                assert checked == (1 if path.stem == 'generic_positions' else 2)
        rows.append(dict(name=path.name, structured=unit['structured'], complete=unit['complete'], comparison=result))
    if a.baseline:
        (a.work/'summary.json').write_text(json.dumps(rows, indent=2)+'\n')
        print(json.dumps(dict(fixtures=len(rows), structured=sum(r['structured'] for r in rows), complete=sum(r['complete'] for r in rows))))
        return

    # These valid scopes do not use the ordinary named-function interface.
    controls = [
        ('class_named_annotate', 'def owner():\n class __annotate__:\n  pass\n return __annotate__\n'),
        ('generic_named_annotate', 'def __annotate__[T](value):\n return value\n'),
    ]
    for name, source in controls:
        unit, result = run(name, h.pyc_bytes(compile(source, name+'.py', 'exec', dont_inherit=True)))
        assert all('unspellable 3.14' not in o['reason'] for o in unit['code_objects']), unit
        rows.append(dict(name=name, control=True, structured=unit['structured'], comparison=result))

    source = 'def f(value):\n    while value:\n        value = step(value)\n    return value\n'
    code = compile(source, 'loop.py', 'exec', dont_inherit=True)
    f = h.find(code, 'f')
    jump = h.nth(f, 'JUMP_BACKWARD')
    test = h.nth(f, 'POP_JUMP_IF_FALSE')
    load = h.nth(f, 'LOAD_FAST_BORROW')
    assert f.co_code[jump.offset+2] == h.OP['CACHE']
    mutations = [
        ('uninterruptible_latch', [(jump.offset, h.OP['JUMP_BACKWARD_NO_INTERRUPT'], jump.arg-1),
                                  (jump.offset+2, h.OP['NOP'], 0)]),
        ('truth_erasure', [(test.offset, h.OP['POP_JUMP_IF_NONE'], None)]),
        ('borrow_flag', [(load.offset, h.OP['LOAD_FAST'], None)]),
        ('inside_condition_latch', [(jump.offset, None, jump.arg-1)]),
    ]
    for name, edits in mutations:
        unit, result = run(name, h.apply(h.pyc_bytes(code), h.patch(f, edits)))
        assert unit['code_objects'][1]['outcome'] != 'structured', (name, unit)
        rows.append(dict(name=name, refused=True, reason=unit['code_objects'][1]['reason']))

    code = compile((root/'fixtures/for_returns.py').read_bytes(), 'returns.py', 'exec', dont_inherit=True)
    f = h.find(code, 'first')
    swap = h.nth(f, 'SWAP')
    unit, result = run('wrong_iterator_return_swap', h.apply(h.pyc_bytes(code), h.patch(f, [(swap.offset, None, 1)])))
    assert unit['code_objects'][1]['outcome'] != 'structured', unit
    rows.append(dict(name='wrong_iterator_return_swap', refused=True))

    code = compile('def f(value):\n    while value is not None:\n        value = step(value)\n    return value\n', 'none.py', 'exec', dont_inherit=True)
    f = h.find(code, 'f')
    test = h.nth(f, 'POP_JUMP_IF_NONE')
    unit, result = run('none_to_unconverted_truth', h.apply(h.pyc_bytes(code), h.patch(f, [(test.offset, h.OP['POP_JUMP_IF_FALSE'], None)])))
    assert unit['code_objects'][1]['outcome'] != 'structured', unit
    rows.append(dict(name='none_to_unconverted_truth', refused=True))

    # Remove the compiler import symbol while leaving the detached child intact.
    code = compile((root/'fixtures/import_context.py').read_bytes(), 'imports.py', 'exec', dont_inherit=True)
    imp = h.nth(code, 'IMPORT_NAME')
    unit, result = run('missing_import_provenance', h.apply(h.pyc_bytes(code), h.patch(code, [(imp.offset, h.OP['NOP'], 0)])))
    # K54 can spell angle's plain callee with a proved empty-stack anchor.
    # It needs no import symbol; measure's fused lookup still must refuse.
    assert unit['structured'] == 1 and not unit['failed'], unit
    assert unit['code_objects'][0]['outcome'] == 'fallback', unit
    assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'angle')['outcome'] == 'structured', unit
    assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'measure')['outcome'] == 'fallback', unit
    rows.append(dict(name='missing_import_provenance', refused=True))

    # A repeated code child must have one creation site for each ordered slot.
    code = compile((root/'fixtures/sibling_context.py').read_bytes(), 'siblings.py', 'exec', dont_inherit=True)
    constants = [i for i, v in enumerate(code.co_consts) if type(v) is types.CodeType]
    assert len(constants) == 2
    second = next(i for i in dis.get_instructions(code) if i.opname == 'LOAD_CONST' and i.arg == constants[1])
    unit, result = run('reused_sibling_site', h.apply(h.pyc_bytes(code), h.patch(code, [(second.offset, None, constants[0])])))
    assert not unit['structured'], unit
    rows.append(dict(name='reused_sibling_site', refused=True))
    code = compile((root/'fixtures/closure_context.py').read_bytes(), 'closure.py', 'exec', dont_inherit=True)
    child = h.find(code, 'outer.<locals>.child')
    copy = h.nth(child, 'COPY_FREE_VARS')
    unit, result = run('closure_wrong_copy_count', h.apply(h.pyc_bytes(code), h.patch(child, [(copy.offset, None, 0)])))
    assert all(o['outcome'] != 'structured' for o in unit['code_objects'] if o['qualified_name'] == 'outer.<locals>.child'), unit
    rows.append(dict(name='closure_wrong_copy_count', refused=True))
    code = compile((root/'fixtures/implicit_context.py').read_bytes(), 'implicit.py', 'exec', dont_inherit=True)
    child = h.find(code, 'owner.<locals>.<genexpr>')
    prologue = h.nth(child, 'RETURN_GENERATOR')
    unit, result = run('implicit_wrong_generator_entry', h.apply(h.pyc_bytes(code), h.patch(child, [(prologue.offset, h.OP['NOP'], 0)])))
    assert all(o['outcome'] != 'structured' for o in unit['code_objects'] if o['qualified_name'] == 'owner.<locals>.<genexpr>'), unit
    rows.append(dict(name='implicit_wrong_generator_entry', refused=True))
    code = compile((root/'fixtures/annotation_fallback_body.py').read_bytes(), 'annotation.py', 'exec', dont_inherit=True)
    ann = h.find(code, '__annotate__')
    compare = h.nth(ann, 'COMPARE_OP')
    unit, result = run('annotation_signature_wrong_guard', h.apply(h.pyc_bytes(code), h.patch(ann, [(compare.offset, None, 88)])))
    assert all(o['outcome'] != 'structured' for o in unit['code_objects'] if o['qualified_name'] == '__annotate__'), unit
    rows.append(dict(name='annotation_signature_wrong_guard', refused=True))
    code = compile('def owner():\n def annotated(value:int):\n  opaque_seed=1.5+2.25\n  return value\n return annotated\n', 'annotation_qual.py', 'exec', dont_inherit=True)
    unit, result = run('annotation_signature_wrong_qualname', h.apply(h.pyc_bytes(code),
        h.bytes_patch(b'owner.<locals>.__annotate__', b'owner.<locals>.__annotate_X')))
    assert not unit['structured'] and not unit['failed'], unit
    rows.append(dict(name='annotation_signature_wrong_qualname', refused=True))
    code = compile((root/'fixtures/explicit_annotate.py').read_bytes(), 'explicit.py', 'exec', dont_inherit=True)
    parent = h.find(code, 'factory')
    store = next(inst for inst in dis.get_instructions(parent) if inst.opname == 'STORE_FAST' and inst.argval == '__annotate__')
    assert parent.co_varnames[0] == 'outer' and parent.co_varnames[1] == 'spare' and 'spare' not in parent.co_cellvars
    unit, result = run('explicit_annotate_wrong_binding', h.apply(h.pyc_bytes(code), h.patch(parent, [(store.offset, None, 1)])))
    assert all(o['outcome'] != 'structured' for o in unit['code_objects'] if o['qualified_name'] == 'factory.<locals>.__annotate__'), unit
    rows.append(dict(name='explicit_annotate_wrong_binding', refused=True))
    unit, result = run('explicit_annotate_wrong_qualname', h.apply(h.pyc_bytes(code),
        h.bytes_patch(b'factory.<locals>.__annotate__', b'factory.<locals>.__annotate_X')))
    assert not unit['structured'], unit
    assert all(o['outcome'] != 'structured' for o in unit['code_objects'] if o['qualified_name'].endswith('__annotate_X')), unit
    rows.append(dict(name='explicit_annotate_wrong_qualname', refused=True))
    (a.work/'summary.json').write_text(json.dumps(rows, indent=2)+'\n')
    print(json.dumps(dict(fixtures=len(list((root/'fixtures').glob('*.py'))), cases=len(rows),
        structured=sum(r.get('structured', 0) for r in rows if not r.get('control')),
        controls=sum(bool(r.get('control')) for r in rows), refused=sum(r.get('refused', False) for r in rows))))


if __name__ == '__main__':
    main()

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only 3.14 round-three controls and hand-built refusal witnesses."""
import argparse
import json
from pathlib import Path
import sys
import struct
sys.path.insert(0, str(Path(__file__).parent))
import compare_code as oracle
import test_314_round2 as helpers

SOURCE = 'first: int = 7\nif enabled:\n    second: str\n'

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path)
    parser.add_argument('--work', required=True, type=Path)
    parser.add_argument('--refresh', action='store_true')
    a = parser.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    root = Path(__file__).parent/'py314c'
    rows = []
    for path in sorted((root/'fixtures').glob('*.py')):
        code = compile(path.read_bytes(), path.name, 'exec', dont_inherit=True)
        unit = helpers.run_driver(a.driver, a.work, path.stem, helpers.pyc_bytes(code))
        result = oracle.compare_paths(a.work/(path.stem+'.pyc'), a.work/(path.stem+'.py'), unit=unit)
        assert unit['complete'] and result['status'] == 'verified', (path.name, result, unit)
        snapshot = root/'expected'/path.name
        if a.refresh:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes((a.work/(path.stem+'.py')).read_bytes())
        else:
            assert snapshot.read_bytes() == (a.work/(path.stem+'.py')).read_bytes(), path.name
        rows.append(dict(name=path.name, status='verified', objects=unit['structured']))
    code = compile(SOURCE, 'counterexamples.py', 'exec', dont_inherit=True)
    ann = helpers.find(code, '__annotate__')
    op = helpers.OP
    cases = [
        ('marker_depth', code, [(helpers.nth(code, 'SET_ADD').offset, None, 2)]),
        ('marker_number', code, [(helpers.nth(code, 'LOAD_SMALL_INT', arg=0).offset, None, 1)]),
        ('cell_slot', code, [(helpers.nth(code, 'MAKE_CELL').offset, None, 1)]),
        ('set_size', code, [(helpers.nth(code, 'BUILD_SET').offset, None, 1)]),
        ('marker_pop', code, [(helpers.nth(code, 'POP_TOP').offset, op['NOP'], 0)]),
        ('membership_kind', ann, [(helpers.nth(ann, 'CONTAINS_OP').offset, None, 1)]),
        ('membership_branch', ann, [(helpers.nth(ann, 'POP_JUMP_IF_FALSE', 1).offset, op['POP_JUMP_IF_TRUE'], None)]),
        ('format_compare', ann, [(helpers.nth(ann, 'COMPARE_OP').offset, None, 4)]),
        ('format_borrow', ann, [(helpers.nth(ann, 'LOAD_FAST_BORROW').offset, op['LOAD_FAST'], None)]),
        ('guard_marker', ann, [(helpers.nth(ann, 'NOT_TAKEN').offset, op['NOP'], 0)]),
        ('store_copy_depth', ann, [(helpers.nth(ann, 'COPY').offset, None, 1)]),
        ('dictionary_return', ann, [(helpers.nth(ann, 'RETURN_VALUE').offset, op['POP_TOP'], 0)]),
    ]
    for name, target, edits in cases:
        payload = helpers.apply(helpers.pyc_bytes(code), helpers.patch(target, edits))
        unit = helpers.run_driver(a.driver, a.work, name, payload)
        assert not unit['complete'] and unit['code_objects'][0]['outcome'] != 'structured', (name, unit)
        assert not unit['structured'], (name, unit)
        rows.append(dict(name=name, status='refused', reason=unit['code_objects'][0]['reason']))
    multiline = compile('def f(a,b):\n    return sink(\n        a,\n        b)\n', 'lines.py', 'exec', dont_inherit=True)
    target = helpers.find(multiline, 'f')
    load = helpers.nth(target, 'LOAD_FAST_BORROW', 0)
    payload = helpers.apply(helpers.pyc_bytes(multiline), helpers.patch(target, [(load.offset, op['LOAD_FAST'], None)]))
    unit = helpers.run_driver(a.driver, a.work, 'multiline_wrong_borrow', payload)
    assert unit['code_objects'][1]['outcome'] != 'structured', unit
    rows.append(dict(name='multiline_wrong_borrow', status='refused', reason=unit['code_objects'][1]['reason']))
    folded = compile('value = 24 * 3600\n', 'fold.py', 'exec', dont_inherit=True)
    fold_cases = [('fold_nonfactor_seed', struct.pack('<i', 24), struct.pack('<i', 23)),
                  ('fold_nonfactor_value', struct.pack('<i', 86400), struct.pack('<i', 86401))]
    for name, old, new in fold_cases:
        unit = helpers.run_driver(a.driver, a.work, name,
            helpers.apply(helpers.pyc_bytes(folded), helpers.bytes_patch(old, new)))
        assert not unit['structured'], (name, unit)
        rows.append(dict(name=name, status='refused', reason=unit['code_objects'][0]['reason']))
    manager_sources = {
        'implicit_suppression_kind': 'def f(m):\n    while True:\n        with m:\n            step()\n',
        'explicit_suppression_target': 'def f(m):\n    while True:\n        with m:\n            step()\n        continue\n',
        'top_latch_kind': 'def f(m):\n    while ready():\n        with m:\n            step()\n',
    }
    for name, text in manager_sources.items():
        code = compile(text, name+'.py', 'exec', dont_inherit=True)
        target = helpers.find(code, 'f')
        if name == 'explicit_suppression_target':
            inst = helpers.nth(target, 'JUMP_BACKWARD_NO_INTERRUPT')
            header = helpers.nth(target, 'NOP')
            argument = (inst.offset+2-header.offset)//2
            assert 0 < argument < 256 and argument != inst.arg
            edits = [(inst.offset, None, argument)]
        else:
            inst = helpers.nth(target, 'JUMP_BACKWARD', 0 if name == 'top_latch_kind' else 1)
            assert target.co_code[inst.offset+2] == op['CACHE'] and 0 < inst.arg < 256
            edits = [(inst.offset, op['JUMP_BACKWARD_NO_INTERRUPT'], inst.arg-1),
                     (inst.offset+2, op['NOP'], 0)]
        payload = helpers.apply(helpers.pyc_bytes(code), helpers.patch(target, edits))
        unit = helpers.run_driver(a.driver, a.work, name, payload)
        assert unit['code_objects'][1]['outcome'] != 'structured', (name, unit)
        assert not unit['code_objects'][1]['reason'].startswith('validation'), (name, unit)
        rows.append(dict(name=name, status='refused', reason=unit['code_objects'][1]['reason']))
    protected = compile('def f(flag):\n    try:\n        if flag:\n            return left()\n        return right()\n    except TypeError:\n        return None\n', 'protected.py', 'exec', dont_inherit=True)
    target = helpers.find(protected, 'f')
    branch = helpers.nth(target, 'POP_JUMP_IF_FALSE')
    payload = helpers.apply(helpers.pyc_bytes(protected), helpers.patch(target, [(branch.offset, op['POP_JUMP_IF_NONE'], None)]))
    unit = helpers.run_driver(a.driver, a.work, 'protected_erased_truth', payload)
    assert unit['code_objects'][1]['outcome'] != 'structured', unit
    rows.append(dict(name='protected_erased_truth', status='refused', reason=unit['code_objects'][1]['reason']))
    display = compile("labels = ['Box', 'Leaf']\nclass Box:\n    pass\nclass Leaf:\n    pass\n", 'display.py', 'exec', dont_inherit=True)
    constants = list(display.co_consts)
    left, right = constants.index('Box'), constants.index('Leaf')
    constants[left], constants[right] = constants[right], constants[left]
    raw = bytearray(display.co_code)
    for inst in helpers.instructions(display):
        if inst.opname == 'LOAD_CONST' and inst.arg in (left, right):
            raw[inst.offset+1] = right if inst.arg == left else left
    # This module has no arguments or locals-plus entries; code.replace does
    # not drop any 3.14 argument-kind bits. Child code objects are untouched.
    mutant = display.replace(co_consts=tuple(constants), co_code=bytes(raw))
    unit = helpers.run_driver(a.driver, a.work, 'display_member_order', helpers.pyc_bytes(mutant))
    assert unit['code_objects'][0]['outcome'] != 'structured', unit
    rows.append(dict(name='display_member_order', status='refused', reason=unit['code_objects'][0]['reason']))
    long_fold = compile('value = 1 << 64\n', 'long_fold.py', 'exec', dont_inherit=True)
    old = bytes([5,0,0,0]) + bytes(8) + bytes([16,0])
    new = bytes([5,0,0,0,1]) + bytes(7) + bytes([16,0])
    payload = helpers.apply(helpers.pyc_bytes(long_fold), helpers.bytes_patch(old, new))
    unit = helpers.run_driver(a.driver, a.work, 'fold_nonpower_long', payload)
    assert not unit['structured'], unit
    rows.append(dict(name='fold_nonpower_long', status='refused', reason=unit['code_objects'][0]['reason']))
    values = compile((root/'fixtures/value_continuation.py').read_bytes(), 'values.py', 'exec', dont_inherit=True)
    target = helpers.find(values, 'choose')
    branch = helpers.nth(target, 'POP_JUMP_IF_FALSE', 1)
    payload = helpers.apply(helpers.pyc_bytes(values), helpers.patch(target, [(branch.offset, op['POP_JUMP_IF_NONE'], None)]))
    unit = helpers.run_driver(a.driver, a.work, 'value_erased_truth', payload)
    assert unit['code_objects'][1]['outcome'] != 'structured', unit
    rows.append(dict(name='value_erased_truth', status='refused', reason=unit['code_objects'][1]['reason']))
    terminal = compile((root/'fixtures/module_terminal.py').read_bytes(), 'terminal.py', 'exec', dont_inherit=True)
    insts = helpers.instructions(terminal)
    compare = helpers.nth(terminal, 'COMPARE_OP')
    branch = next(i for i in insts if i.offset > compare.offset and i.opname == 'POP_JUMP_IF_FALSE')
    payload = helpers.apply(helpers.pyc_bytes(terminal), helpers.patch(terminal, [(branch.offset, op['POP_JUMP_IF_NONE'], None)]))
    unit = helpers.run_driver(a.driver, a.work, 'terminal_erased_truth', payload)
    assert unit['code_objects'][0]['outcome'] != 'structured', unit
    rows.append(dict(name='terminal_erased_truth', status='refused', reason=unit['code_objects'][0]['reason']))
    early_none = compile((root/'fixtures/module_none.py').read_bytes(), 'early_none.py', 'exec', dont_inherit=True)
    tail = helpers.nth(early_none, 'RETURN_VALUE')
    load = next(i for i in reversed(helpers.instructions(early_none)) if i.offset < tail.offset and i.opname == 'LOAD_CONST')
    wrong_slot = next(i for i,v in enumerate(early_none.co_consts) if type(v) is tuple)
    payload = helpers.apply(helpers.pyc_bytes(early_none), helpers.patch(early_none, [(load.offset, None, wrong_slot)]))
    unit = helpers.run_driver(a.driver, a.work, 'module_non_none_epilogue', payload)
    assert unit['code_objects'][0]['outcome'] != 'structured', unit
    rows.append(dict(name='module_non_none_epilogue', status='refused', reason=unit['code_objects'][0]['reason']))
    positive = compile((root/'fixtures/positive_loop.py').read_bytes(), 'positive.py', 'exec', dont_inherit=True)
    target = helpers.find(positive, 'identity')
    jump = helpers.nth(target, 'JUMP_BACKWARD')
    # JUMP_BACKWARD owns a cache word in 3.14; its uninterruptible variant
    # does not. Keep a valid instruction stream and the original target.
    assert target.co_code[jump.offset+2] == op['CACHE'] and 0 < jump.arg < 256
    payload = helpers.apply(helpers.pyc_bytes(positive), helpers.patch(target, [
        (jump.offset, op['JUMP_BACKWARD_NO_INTERRUPT'], jump.arg-1),
        (jump.offset+2, op['NOP'], 0)]))
    unit = helpers.run_driver(a.driver, a.work, 'positive_uninterruptible_latch', payload)
    assert unit['code_objects'][1]['outcome'] != 'structured', unit
    assert not unit['code_objects'][1]['reason'].startswith('validation'), unit
    rows.append(dict(name='positive_uninterruptible_latch', status='refused', reason=unit['code_objects'][1]['reason']))
    for name, text in [('reserved_module_key', 'candidate: int\n'),
                       ('reserved_class_key', 'class Box:\n    candidate: int\n')]:
        code = compile(text, name+'.py', 'exec', dont_inherit=True)
        payload = helpers.apply(helpers.pyc_bytes(code), helpers.bytes_patch(b'candidate', b'__debug__'))
        unit = helpers.run_driver(a.driver, a.work, name, payload)
        assert not unit['complete'], (name, unit)
        owner = unit['code_objects'][0 if name == 'reserved_module_key' else 1]
        assert owner['outcome'] != 'structured', (name, unit)
        rows.append(dict(name=name, status='refused', reason=owner['reason']))
    for name, text, before, after in [
        ('module_debug_value', 'field: candidate\n', b'candidate', b'__debug__'),
        ('class_debug_value', 'class Box:\n    field: candidate\n', b'candidate', b'__debug__'),
        ('class_class_value', 'class Box:\n    field: candidate\n', b'candidate', b'__class__'),
        ('class_super_value', 'class Box:\n    field: other\n', b'other', b'super'),
        ('class_dictionary_value', 'class Box:\n    field: candidateName\n', b'candidateName', b'__classdict__'),
    ]:
        code = compile(text, name+'.py', 'exec', dont_inherit=True)
        payload = helpers.apply(helpers.pyc_bytes(code), helpers.bytes_patch(before, after))
        unit = helpers.run_driver(a.driver, a.work, name, payload)
        owner = unit['code_objects'][0 if name.startswith('module') else 1]
        assert not unit['complete'] and owner['outcome'] != 'structured', (name, unit)
        rows.append(dict(name=name, status='refused', reason=owner['reason']))
    for name, text, change in [
        ('module_annotation_qualname', 'field: int\n', dict(co_qualname='different')),
        ('class_annotation_qualname', 'class Box:\n    field: int\n', dict(co_qualname='different')),
        ('module_annotation_stacksize', 'field: int\n', dict(co_stacksize=4)),
    ]:
        code = compile(text, name+'.py', 'exec', dont_inherit=True)
        target = helpers.find(code, 'Box.__annotate__' if name.startswith('class') else '__annotate__')
        if name.endswith('stacksize'):
            change = dict(co_stacksize=target.co_stacksize+1)
        mutant = target.replace(**change)
        def replace_child(parent):
            return parent.replace(co_consts=tuple(mutant if c is target else replace_child(c)
                if type(c) is type(parent) else c for c in parent.co_consts))
        payload = helpers.pyc_bytes(replace_child(code))
        # CodeType.replace drops the 3.14 positional-argument kind bit.
        # Restore it so only the intended metadata field differs.
        kinds = b's'+struct.pack('<i', 1+len(target.co_freevars))+b'\x20'+b'\x80'*len(target.co_freevars)
        corrected = kinds[:5]+b'\x22'+kinds[6:]
        assert payload.count(kinds) == 1, (name, payload.count(kinds))
        payload = payload.replace(kinds, corrected, 1)
        unit = helpers.run_driver(a.driver, a.work, name, payload)
        owner = unit['code_objects'][0 if name.startswith('module') else 1]
        assert not unit['complete'] and owner['outcome'] != 'structured', (name, unit)
        rows.append(dict(name=name, status='refused', reason=owner['reason']))
    code = compile('"""documentation"""\nfield: int\n', 'prologue.py', 'exec', dont_inherit=True)
    insts = helpers.instructions(code)
    assert [i.opname for i in insts[:9]] == ['MAKE_CELL', 'RESUME', 'LOAD_CONST', 'MAKE_FUNCTION',
        'STORE_NAME', 'BUILD_SET', 'STORE_NAME', 'LOAD_CONST', 'STORE_NAME']
    raw = code.co_code
    mutant = raw[:4]+raw[14:18]+raw[4:14]+raw[18:]
    payload = helpers.apply(helpers.pyc_bytes(code), helpers.bytes_patch(raw, mutant))
    unit = helpers.run_driver(a.driver, a.work, 'module_document_before_prologue', payload)
    assert not unit['complete'] and unit['code_objects'][0]['outcome'] != 'structured', unit
    rows.append(dict(name='module_document_before_prologue', status='refused', reason=unit['code_objects'][0]['reason']))
    (a.work/'results.json').write_text(json.dumps(rows, indent=2)+'\n', encoding='utf-8')
    counterexamples = sum(r['status'] == 'refused' for r in rows)
    print(json.dumps(dict(controls=len(rows)-counterexamples, counterexamples=counterexamples, rows=rows), indent=2))

if __name__ == '__main__':
    main()

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only 3.14 allocation recovery controls and one-fact refusals."""
import argparse
import collections
import dis
import hashlib
import json
import opcode
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_proof_gaps import rebuild, table_parse, table_build
from test_k53 import swap_constants
import damaged_pyc
import test_314_round2 as h

def code_identity(data, node):
    """Qualified name and first line of a code node of a dereferenced payload."""
    name = data[slice(*node.fields['qualname'].payload)]
    line = [offset for field, offset in node.ints if field == 'firstlineno']
    return name, data[line[0]:line[0] + 4] if line else None

def preserved_payload(code, original):
    """CodeType.replace drops 3.14 parameter bits. Keep the compiler's bytes.

    Expand only marshal references, then restore each original kinds field in
    place. This preserves scalar/code values and prevents a shared byte string
    from accidentally changing another field during a mutation.
    """
    original_bytes = h.pyc_bytes(original)
    prior, top = damaged_pyc.walk(original_bytes, 16, '3.14')
    original_bytes = original_bytes[:16] + bytes(damaged_pyc.deref(prior, top))
    prior, _ = damaged_pyc.walk(original_bytes, 16, '3.14')
    # R9: match code objects in walk order; equal qualnames (two lambdas, a
    # redefined function) with different locals made a name key ambiguous.
    kinds = []
    for node in prior.nodes:
        if node.type != ord('c'):
            continue
        name = damaged_pyc.resolve(prior, node.fields['qualname'])
        value = damaged_pyc.resolve(prior, node.fields['localspluskinds'])
        kinds.append((original_bytes[slice(*name.payload)], original_bytes[slice(*value.payload)],
                      code_identity(original_bytes, node)))
    raw = h.pyc_bytes(code)
    walker, root = damaged_pyc.walk(raw, 16, '3.14')
    raw = raw[:16] + bytes(damaged_pyc.deref(walker, root))
    walker, _ = damaged_pyc.walk(raw, 16, '3.14')
    payload = bytearray(raw)
    codes = [node for node in walker.nodes if node.type == ord('c')]
    assert len(codes) == len(kinds)
    for node, (original_name, expected, identity) in zip(codes, kinds):
        name = raw[slice(*node.fields['qualname'].payload)]
        value = node.fields['localspluskinds']
        assert name == original_name
        # I13: the qualified name and the first line must match at every walk
        # position, so a reordered code object is rejected, not given the
        # other object's kinds field.
        assert code_identity(raw, node) == identity, 'code objects reordered'
        assert value.payload[1]-value.payload[0] == len(expected)
        payload[slice(*value.payload)] = expected
    return bytes(payload)

def find(code, name):
    if code.co_name == name:
        return code
    for child in code.co_consts:
        if type(child) is types.CodeType:
            value = find(child, name)
            if value is not None:
                return value
    return None

def change_word(code, name, argument=None, replacement=None, last=False):
    ops = [i for i in dis.get_instructions(code) if i.opname == name]
    assert ops, (code.co_name, name)
    ins = ops[-1] if last else ops[0]
    raw = bytearray(code.co_code)
    if replacement is not None:
        raw[ins.offset] = opcode.opmap[replacement]
    if argument is not None:
        assert 0 <= argument < 256
        raw[ins.offset + 1] = argument
    return code.replace(co_code=bytes(raw))

def constant(code, slot, value):
    values = list(code.co_consts)
    values[slot] = value
    return code.replace(co_consts=tuple(values))

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--diagnostic', action='store_true', help='record refusal outcomes before enforcing them')
    args = p.parse_args()
    assert sys.version_info[:2] == (3, 14)
    args.work.mkdir(parents=True, exist_ok=True)
    rows = []
    totals = collections.Counter()
    templates = {}
    def check(name, code, target=None, snapshot=None):
        pyc = args.work/(name+'.pyc')
        source = args.work/(name+'.py')
        unit_path = args.work/(name+'.unit.json')
        compare_path = args.work/(name+'.compare.json')
        pyc.write_bytes(preserved_payload(code, templates.get(code.co_filename, code)))
        proc = subprocess.run([str(args.driver.resolve()), str(pyc), str(source)], capture_output=True,
                              timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        unit_path.write_text(json.dumps(unit, indent=2)+'\n', encoding='utf-8')
        command = [sys.executable, '-I', '-B', str(HERE/'compare_code.py'), '--original', str(pyc),
                   '--source', str(source), '--unit-report', str(unit_path), '--flags', hex(code.co_flags & 0x1fe0000), '--json']
        compared = subprocess.run(command, capture_output=True, timeout=60,
                                  creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        result = json.loads(compared.stdout)
        compare_path.write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
        assert result['status'] != 'does_not_compile', (name, result)
        if unit['structured']:
            assert compared.returncode == 0 and result['status'] in ('verified', 'incomplete'), (name, unit, result)
            assert unit['structured'] == sum(o['status']=='verified' for o in result['code_objects']), (name, result)
        else:
            compile(source.read_bytes(), name, 'exec', dont_inherit=True, optimize=0)
        refused = True
        if target:
            objects = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == target]
            assert objects, (name, target)
            refused = all(o['outcome'] != 'structured' and o['reason'] for o in objects)
            if not args.diagnostic:
                assert refused, (name, target, unit, result)
            totals['refusals' if refused else 'unexpected_acceptances'] += 1
        else:
            assert unit['complete'] and result['status']=='verified', (name, unit, result)
            totals['fixtures' if snapshot else 'controls'] += 1
        if snapshot:
            if args.update_snapshots:
                snapshot.parent.mkdir(parents=True, exist_ok=True)
                snapshot.write_bytes(source.read_bytes())
            if not args.diagnostic or snapshot.exists():
                assert snapshot.read_bytes() == source.read_bytes(), (name, 'snapshot differs')
        totals['verified_objects'] += unit['structured']
        rows.append(dict(name=name, target=target, refused=bool(target and refused),
                         sha256=hashlib.sha256(pyc.read_bytes()).hexdigest(), command=command, unit=unit, comparison=result))
        (args.work/'summary.json').write_text(json.dumps(dict(totals=totals, rows=rows), indent=2)+'\n', encoding='utf-8')
        print(name, result['status'], 'refused' if target and refused else 'accepted', flush=True)

    fixtures = {}
    for path in sorted((HERE/'k68/fixtures').glob('*.py')):
        code = compile(path.read_bytes(), 'k68/'+path.name, 'exec', dont_inherit=True, optimize=0)
        fixtures[path.stem] = code
        templates[code.co_filename] = code
        check(path.stem, code, snapshot=HERE/'k68/expected'/path.name)
    handlers = fixtures['handler_exits']
    folds = fixtures['folded_operands']
    cache = fixtures['pool_cache']
    check('cache_permutation_control', rebuild(cache, 'mixed_results', lambda c: swap_constants(c, 1, 2)))
    check('cache_order', rebuild(cache, 'power_cache', lambda c: swap_constants(c, 1, 2)), 'power_cache')
    target = 'empty_handler'
    for label, opname, argument in [('pop_operand', 'POP_EXCEPT', 1), ('return_operand', 'RETURN_VALUE', 1),
                                    ('marker_operand', 'NOT_TAKEN', 1)]:
        check('handler_'+label, rebuild(handlers, target, lambda c, n=opname, a=argument: change_word(c, n, a, last=n=='RETURN_VALUE')), target)
    check('handler_marker_kind', rebuild(handlers, target, lambda c: change_word(c, 'NOP', 0, 'NOT_TAKEN')), target)
    check('handler_borrow', rebuild(handlers, target, lambda c: change_word(c, 'LOAD_FAST_BORROW', replacement='LOAD_FAST')), target)
    check('handler_checked', rebuild(handlers, target, lambda c: change_word(c, 'LOAD_FAST_BORROW', replacement='LOAD_FAST_CHECK')), target)
    def colliding_names(c):
        names = list(c.co_names)
        assert names[:2] == ['value', 'LookupError']
        names[0], names[1] = names[1], names[0]
        return c.replace(co_names=tuple(names))
    check('handler_global_local_collision', rebuild(handlers, target, colliding_names), target)
    check('handler_stack', rebuild(handlers, target, lambda c: c.replace(co_stacksize=c.co_stacksize+1)), target)
    check('handler_unused', rebuild(handlers, target, lambda c: c.replace(co_consts=c.co_consts+('unreferenced',))), target)
    def depth(c):
        entries = table_parse(c.co_exceptiontable)
        entries[0] = (*entries[0][:3], entries[0][3]+1, entries[0][4])
        return c.replace(co_exceptiontable=table_build(entries))
    check('handler_table_depth', rebuild(handlers, target, depth), target)
    def endpoint(c):
        entries = table_parse(c.co_exceptiontable)
        entries[0] = (entries[0][0], entries[0][1]+2, *entries[0][2:])
        return c.replace(co_exceptiontable=table_build(entries))
    check('handler_table_end', rebuild(handlers, target, endpoint), target)
    check('fold_seed_type', rebuild(folds, 'shifted_seed', lambda c: constant(c, 0, True)), 'shifted_seed')
    # K91: the changed retained seed is now spelled by the late fold respelling
    # ('3 + 2147483644' recompiles to the same pool, strict comparator verified),
    # so this existing case is an accepted control; wrong seeds stay covered by
    # fold_seed_type, fold_string_seed and fold_int64_limit.
    check('fold_seed_value', rebuild(folds, 'power_seed', lambda c: constant(c, 0, 3)))
    check('fold_string_seed', rebuild(folds, 'repeated_seed', lambda c: constant(c, 0, '+')), 'repeated_seed')
    check('fold_unused', rebuild(folds, 'power_seed', lambda c: c.replace(co_consts=c.co_consts+('unreferenced',))), 'power_seed')
    check('fold_stack', rebuild(folds, 'protected_seed', lambda c: c.replace(co_stacksize=c.co_stacksize+1)), 'protected_seed')
    check('fold_suffix_order', rebuild(folds, 'folded_suffix', lambda c: swap_constants(c, 1, 3)), 'folded_suffix')
    check('fold_small_integer_pool_slot', rebuild(folds, 'folded_suffix', lambda c: swap_constants(c, 0, 1)), 'folded_suffix')
    def comparison_flag(c, index):
        comparisons = [i for i in dis.get_instructions(c) if i.opname == 'COMPARE_OP']
        raw = bytearray(c.co_code)
        raw[comparisons[index].offset + 1] ^= 16
        return c.replace(co_code=bytes(raw))
    for index in (0, 1):
        check('fold_compare_flag_%d' % index,
              rebuild(folds, 'folded_suffix', lambda c, i=index: comparison_flag(c, i)), 'folded_suffix')
    check('fold_int64_limit', rebuild(folds, 'power_seed', lambda c: constant(c, 1, 2**64-1)), 'power_seed')
    for size in (4096, 4097):
        code = compile("def repeated_limit(value):\n    marker = 'x' * 4096\n    if value:\n        return marker\n    return 'x'\n", 'k68/repeat-limit', 'exec', dont_inherit=True, optimize=0)
        templates[code.co_filename] = code
        if size == 4097:
            code = rebuild(code, 'repeated_limit', lambda c: constant(c, next(i for i,v in enumerate(c.co_consts) if type(v) is str and len(v)==4096), 'x'*size))
        check('repeat_%d'%size, code, 'repeated_limit' if size==4097 else None)
    for count in (32, 33):
        text = 'def suffix_limit(obj):\n'
        text += ''.join('    obj.value%d = 1 << %d\n' % (j, 9+j) for j in range(count))
        text += '    return 1\n'
        code = compile(text, 'k68/suffix-limit', 'exec', dont_inherit=True, optimize=0)
        templates[code.co_filename] = code
        check('suffix_%d'%count, code, 'suffix_limit' if count==33 else None)
    for count in (64, 65):
        text = 'def edit_limit(obj):\n' + '    obj.value = 1 << 9\n' * count + '    return 1\n'
        code = compile(text, 'k68/edit-limit', 'exec', dont_inherit=True, optimize=0)
        templates[code.co_filename] = code
        check('edits_%d'%count, code, 'edit_limit' if count==65 else None)
    print(json.dumps(dict(totals=totals), sort_keys=True))
    return 0

if __name__ == '__main__':
    raise SystemExit(main())

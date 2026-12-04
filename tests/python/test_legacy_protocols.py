# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original legacy protocol probes. Compilation only, including emitted output."""
import argparse
import dis
import importlib.util
import io
import json
import marshal
from pathlib import Path
import py_compile
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from legacy_cleanup_k39_snapshots import protocol_snapshot, refresh_protocol_snapshot

def legacy_load(path):
    data = Path(path).read_bytes()
    header = 12 if sys.version_info[:2] == (3, 6) else 16
    if not header < len(data) <= oracle.MAX_BYTES or data[:4] != importlib.util.MAGIC_NUMBER:
        raise ValueError('invalid pyc size or magic')
    stream = io.BytesIO(data[header:])
    code = marshal.load(stream)
    if type(code) is not types.CodeType or stream.read(1):
        raise ValueError('expected one code object')
    return code

def changed(code, **values):
    if hasattr(code, 'replace'):
        return code.replace(**values)
    fields = ('co_argcount', 'co_kwonlyargcount', 'co_nlocals', 'co_stacksize', 'co_flags',
              'co_code', 'co_consts', 'co_names', 'co_varnames', 'co_filename', 'co_name',
              'co_firstlineno', 'co_lnotab', 'co_freevars', 'co_cellvars')
    return types.CodeType(*(values.get(name, getattr(code, name)) for name in fields))

def child_names(code, position=()):
    assert len(position) <= 64
    result = {position: code.co_name}
    ordinal = 0
    for item in code.co_consts:
        if type(item) is types.CodeType:
            result.update(child_names(item, position+(ordinal,)))
            ordinal += 1
    return result

def malformed(args):
    module = compile('def probe(value):\n yield from value\n', '<own-protocol>', 'exec', dont_inherit=True, optimize=0)
    child = next(c for c in module.co_consts if type(c) is types.CodeType)
    cases = [('mixed-flags', changed(child, co_flags=child.co_flags | 0x80)),
             ('stacksize', changed(child, co_stacksize=child.co_stacksize + 1))]
    for instruction in dis.get_instructions(child):
        if instruction.opname in ('GET_YIELD_FROM_ITER', 'YIELD_FROM'):
            data = bytearray(child.co_code)
            data[instruction.offset] = dis.opmap['NOP']
            data[instruction.offset+1] = 0
            cases.append((instruction.opname, changed(child, co_code=bytes(data))))
        if instruction.opname == 'LOAD_CONST' and instruction.argval is None and not any(name == 'delegation-sentinel' for name, _ in cases):
            constants = list(child.co_consts)
            constants[instruction.arg] = True
            cases.append(('delegation-sentinel', changed(child, co_consts=tuple(constants))))
    header = importlib.util.MAGIC_NUMBER + bytes(8 if sys.version_info[:2] == (3, 6) else 12)
    for name, bad_child in cases:
        constants = tuple(bad_child if c is child else c for c in module.co_consts)
        pyc = args.work/('bad-'+name+'.pyc')
        pyc.write_bytes(header + marshal.dumps(changed(module, co_consts=constants)))
        native = subprocess.run([str(args.driver), str(pyc), str(pyc.with_suffix('.py'))],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
        assert native.returncode in (0, 1, 2), (name, native.returncode)
        unit = json.loads(native.stdout)
        assert not any(c['qualified_name'].endswith('probe') and c['outcome'] == 'structured'
                       for c in unit['code_objects']), (name, unit)
    scope_module = compile('def probe(values):\n return [item for item in values]\n', '<own-scope>', 'exec', dont_inherit=True, optimize=0)
    outer = next(c for c in scope_module.co_consts if type(c) is types.CodeType)
    scope = next(c for c in outer.co_consts if type(c) is types.CodeType)
    for name, bad_scope in [('input-name', changed(scope, co_varnames=('.1',)+scope.co_varnames[1:])),
                            ('keyword-argument', changed(scope, co_kwonlyargcount=1))]:
        bad_outer = changed(outer, co_consts=tuple(bad_scope if c is scope else c for c in outer.co_consts))
        bad_module = changed(scope_module, co_consts=tuple(bad_outer if c is outer else c for c in scope_module.co_consts))
        pyc = args.work/('bad-comprehension-'+name+'.pyc')
        pyc.write_bytes(header + marshal.dumps(bad_module))
        native = subprocess.run([str(args.driver), str(pyc), str(pyc.with_suffix('.py'))],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
        assert native.returncode in (0, 1, 2), (name, native.returncode)
        unit = json.loads(native.stdout)
        assert not unit['complete'], (name, unit)
        assert not any(c['qualified_name'].endswith('<listcomp>') and c['outcome'] == 'structured'
                       for c in unit['code_objects']), (name, unit)
    return len(cases) + 2

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--baseline', action='store_true')
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    oracle.load_pyc = legacy_load
    rows = []
    for path in sorted((HERE/'legacy_protocols/inputs').glob('*.py')):
        pyc = a.work/(path.stem+'.pyc')
        source = pyc.with_suffix('.out.py')
        py_compile.compile(str(path), str(pyc), doraise=True, optimize=0)
        native = subprocess.run([str(a.driver), str(pyc), str(source)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=30)
        unit = json.loads(native.stdout)
        compile(source.read_bytes(), '<emitted>', 'exec', dont_inherit=True, optimize=0)
        comparison = oracle.compare_paths(pyc, source, unit=unit)
        row = dict(fixture=path.name, unit=unit, comparison=comparison)
        rows.append(row)
        if not a.baseline:
            assert comparison['status'] in ('verified', 'incomplete'), row
            # Guarded assertions are a LOAD_GLOBAL protocol through 3.8; 3.9
            # Boolean raise regions belong to the generic branch recovery and
            # 3.6 keeps `not a or b` as a value operation. Snapshots pin them.
            tolerant = ('detached', 'ambiguous_positions', 'protected_suspension', 'async_iteration', 'assert_disjunction')
            if sys.version_info[:2] in ((3, 6), (3, 9)):
                tolerant += ('assert_guarded',)
            if path.stem not in tolerant:
                assert unit['complete'], row
                assert comparison['status'] == 'verified', row
            else:
                if unit['complete']:
                    assert comparison['status'] == 'verified', row
                original = legacy_load(pyc)
                emitted = compile(source.read_bytes(), '<emitted>', 'exec', dont_inherit=True, optimize=0)
                assert child_names(original) == child_names(emitted), (child_names(original), child_names(emitted))
                before = [c for c in original.co_consts if type(c) is types.CodeType]
                after = [c for c in emitted.co_consts if type(c) is types.CodeType]
                assert len(before) == len(after), ([c.co_name for c in before], [c.co_name for c in after])
                assert [c.co_name for c in before] == [c.co_name for c in after]
                assert oracle.compare_objects(before[-1], after[-1])['status'] == 'verified'
            snapshot = HERE/'legacy_protocols/expected'/('py%d%d' % sys.version_info[:2])/(path.stem+'.py')
            original_snapshot = snapshot
            snapshot = protocol_snapshot(snapshot, a.update_snapshots)
            if a.update_snapshots:
                snapshot.parent.mkdir(parents=True, exist_ok=True)
                snapshot.write_bytes(source.read_bytes())
                refresh_protocol_snapshot(original_snapshot, snapshot)
            else:
                assert snapshot.read_bytes() == source.read_bytes(), str(snapshot)
    negatives = 0 if a.baseline else malformed(a)
    (a.work/'summary.json').write_text(json.dumps(dict(fixtures=rows, malformed=negatives), indent=2), encoding='utf-8')
    print('compile-only legacy protocol fixtures:', len(rows), 'malformed:', negatives)
    return 0

if __name__ == '__main__':
    sys.exit(main())

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only P10 protocol gate, strict recursive comparison and snapshots."""
import argparse
import dis
import hashlib
import importlib.util
import json
import marshal
from pathlib import Path
import struct
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle

def rejected(driver, work, name, code, limit=None):
    compiled, output = work / (name + '.pyc'), work / (name + '.py')
    compiled.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))
    command = [str(driver), str(compiled), str(output)]
    if limit is not None:
        command.append(str(limit))
    process = subprocess.run(command, capture_output=True, text=True, timeout=30)
    if process.returncode not in (1, 2):
        raise AssertionError(name + ': hostile or capped input published as structured: ' + process.stdout)
    if process.returncode == 2:
        unit = json.loads(process.stdout)
        if not all(row['reason'] for row in unit['code_objects'] if row['outcome'] != 'structured'):
            raise AssertionError('unnamed refusal: ' + name)
        compile(output.read_bytes(), name, 'exec', dont_inherit=True)

def hostile(driver, work):
    count = 0
    source = 'def f(x):\n match x:\n  case [a, b]: return a\n  case _: return 0\n'
    base = compile(source, 'match-mutation', 'exec', dont_inherit=True)
    child = next(c for c in base.co_consts if isinstance(c, types.CodeType))
    for name, instruction, replacement, argument in (
        ('mapping-in-sequence', 'MATCH_SEQUENCE', 'MATCH_MAPPING', None),
        ('unpack-size', 'UNPACK_SEQUENCE', None, 3),
        ('inverted-test', next(i.opname for i in dis.get_instructions(child) if 'JUMP' in i.opname and 'FALSE' in i.opname),
         next(n for n in dis.opmap if n == ('POP_JUMP_IF_TRUE' if sys.version_info >= (3, 12) else 'POP_JUMP_FORWARD_IF_TRUE' if sys.version_info >= (3, 11) else 'POP_JUMP_IF_TRUE')), None)):
        raw = bytearray(child.co_code)
        target = next(i for i in dis.get_instructions(child) if i.opname == instruction)
        if replacement is not None:
            raw[target.offset] = dis.opmap[replacement]
        if argument is not None:
            raw[target.offset + 1] = argument
        altered = child.replace(co_code=bytes(raw))
        code = base.replace(co_consts=tuple(altered if c is child else c for c in base.co_consts))
        rejected(driver, work, name, code)
        count += 1
    rejected(driver, work, 'work-limit', base, 1)
    count += 1
    locals_list = list(child.co_varnames)
    locals_list[1] = '_'
    changed = child.replace(co_varnames=tuple(locals_list))
    rejected(driver, work, 'wildcard-capture-store', base.replace(co_consts=tuple(changed if c is child else c for c in base.co_consts)))
    count += 1
    for name, pattern in (('duplicate-mapping-keys', '{"a": a, "b": b}'), ('duplicate-class-keywords', 'C(a=a, b=b)')):
        base = compile('def f(x):\n match x:\n  case ' + pattern + ': return a\n  case _: return 0\n', name, 'exec', dont_inherit=True)
        child = next(c for c in base.co_consts if isinstance(c, types.CodeType))
        changed = child.replace(co_consts=tuple(('a', 'a') if type(c) is tuple and c == ('a', 'b') else c for c in child.co_consts))
        rejected(driver, work, name, base.replace(co_consts=tuple(changed if c is child else c for c in base.co_consts)))
        count += 1
    names = ', '.join('a%d' % i for i in range(257))
    code = compile('def f(x):\n match x:\n  case [' + names + ']: return 1\n  case _: return 0\n', 'pattern-cap', 'exec', dont_inherit=True)
    rejected(driver, work, 'pattern-cap', code)
    count += 1
    nested = ''.join(' ' * i + 'def nested%d():\n' % i for i in range(50))
    nested += ' ' * 50 + 'match value:\n' + ' ' * 51 + 'case [a, b]: return a\n' + ' ' * 51 + 'case _: return 0\n'
    rejected(driver, work, 'protocol-depth-cap', compile(nested, 'depth-cap', 'exec', dont_inherit=True))
    count += 1
    if sys.version_info >= (3, 12):
        base = compile('type Alias[T: int] = tuple[T]\n', 'annotation-mutation', 'exec', dont_inherit=True)
        scope = next(c for c in base.co_consts if isinstance(c, types.CodeType))
        bound = next(c for c in scope.co_consts if isinstance(c, types.CodeType) and c.co_name == 'T')
        changed = scope.replace(co_consts=tuple(bound.replace(co_name='Other') if c is bound else c for c in scope.co_consts))
        rejected(driver, work, 'bound-scope-name', base.replace(co_consts=tuple(changed if c is scope else c for c in base.co_consts)))
        count += 1
        raw = bytearray(scope.co_code)
        target = next(i for i in dis.get_instructions(scope) if i.opname == 'CALL_INTRINSIC_2' and i.arg == 2)
        raw[target.offset + 1] = 3
        changed = scope.replace(co_code=bytes(raw))
        rejected(driver, work, 'bound-constraint-intrinsic', base.replace(co_consts=tuple(changed if c is scope else c for c in base.co_consts)))
        count += 1
        base = compile('type Alias = int\n', 'alias-doc-slot', 'exec', dont_inherit=True)
        child = next(c for c in base.co_consts if isinstance(c, types.CodeType))
        changed = child.replace(co_consts=('not-an-annotation-docstring',) + child.co_consts[1:])
        rejected(driver, work, 'alias-doc-slot', base.replace(co_consts=tuple(changed if c is child else c for c in base.co_consts)))
        count += 1
    return count

def namespace_fallback(driver, work):
    if sys.version_info < (3, 12):
        return 0
    source = 'class Example[T]:\n type Item = T\ndef healthy(value):\n return value\n'
    compiled, output = work / 'namespace-fallback.pyc', work / 'namespace-fallback.py'
    code = compile(source, 'namespace-fallback', 'exec', dont_inherit=True)
    compiled.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))
    process = subprocess.run([str(driver), str(compiled), str(output)], capture_output=True, text=True, timeout=30)
    if process.returncode != 2:
        raise AssertionError('namespace fallback should be explicit and incomplete: ' + process.stdout)
    unit = json.loads(process.stdout)
    result = oracle.compare_paths(compiled, output, unit=unit)
    if result['status'] != 'incomplete' or not any(row['outcome'] == 'structured' and row['qualified_name'] == 'healthy' for row in unit['code_objects']):
        raise AssertionError('namespace fallback lost its interface or structured sibling: ' + json.dumps(result))
    return 1

def ordinary_copy(driver, work):
    # COPY used by an augmented receiver is distinct from a match subject.
    source = 'def adjust(box):\n box.value -= 1\n if box.value <= 0:\n  box.finish()\n return box.value\n'
    compiled, output = work / 'ordinary-copy.pyc', work / 'ordinary-copy.py'
    code = compile(source, 'ordinary-copy', 'exec', dont_inherit=True)
    compiled.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))
    process = subprocess.run([str(driver), str(compiled), str(output)], capture_output=True, text=True, timeout=30)
    if process.returncode or oracle.compare_paths(compiled, output)['status'] != 'verified':
        raise AssertionError('ordinary augmented receiver was misclassified as a match: ' + process.stdout)
    return 1

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    parser.add_argument('--observe', action='store_true')
    args = parser.parse_args()
    if not args.observe and not args.update_snapshots:
        manifest = json.loads((HERE / 'protocols/manifest.json').read_text())
        actual = {p.relative_to(HERE / 'protocols').as_posix() for folder in ('src', 'expected')
                  for p in (HERE / 'protocols' / folder).rglob('*.py')}
        if actual != {row['path'] for row in manifest['files']}:
            raise AssertionError('protocol fixture manifest file set differs')
        for row in manifest['files']:
            if hashlib.sha256((HERE / 'protocols' / row['path']).read_bytes()).hexdigest() != row['sha256']:
                raise AssertionError('protocol fixture hash differs: ' + row['path'])
    args.work.mkdir(parents=True, exist_ok=True)
    release = 'py%d%d' % sys.version_info[:2]
    rows = []
    for source in sorted((HERE / 'protocols/src').glob('*.py')):
        if source.name.startswith('pep') and sys.version_info < (3, 12):
            continue
        compiled = args.work / (source.stem + '.pyc')
        output = args.work / source.name
        code = compile(source.read_bytes(), source.name, 'exec', dont_inherit=True)
        compiled.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))
        process = subprocess.run([str(args.driver), str(compiled), str(output)], capture_output=True, text=True, timeout=30)
        if process.returncode not in (0, 1, 2):
            raise AssertionError('driver crashed: ' + process.stderr)
        unit = json.loads(process.stdout)
        comparison = oracle.compare_paths(compiled, output, unit=None if unit['complete'] else unit)
        row = {'path': source.name, 'complete': unit['complete'], 'unit': unit, 'comparison': comparison,
               'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
               'compiled_sha256': hashlib.sha256(compiled.read_bytes()).hexdigest(),
               'output_sha256': hashlib.sha256(output.read_bytes()).hexdigest(),
               'compile_settings': {'mode': 'exec', 'optimize': 0, 'flags': 0, 'dont_inherit': True}}
        rows.append(row)
        print(source.name, comparison['status'], [x['reason'] for x in unit['code_objects'] if x['reason']], flush=True)
        print(json.dumps(comparison) if comparison['status'] in ('mismatch', 'does_not_compile') else '', flush=True)
        if not args.observe and (not unit['complete'] or comparison['status'] != 'verified'):
            raise AssertionError(json.dumps(row, indent=2))
        snapshot = HERE / 'protocols/expected' / release / source.name
        if args.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        elif not args.observe and (not snapshot.exists() or snapshot.read_bytes() != output.read_bytes()):
            raise AssertionError('snapshot differs: ' + str(snapshot))
    hostile_count = hostile(args.driver, args.work)
    partial_count = namespace_fallback(args.driver, args.work)
    ordinary_count = ordinary_copy(args.driver, args.work)
    report = {'interpreter': oracle.fingerprint(), 'fixtures': rows, 'hostile': hostile_count, 'partial_protocols': partial_count,
              'ordinary_copy_regressions': ordinary_count}
    (args.work / 'report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return 0

if __name__ == '__main__':
    sys.exit(main())

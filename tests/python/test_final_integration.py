# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only cleanup/protocol compositions through every batch input path."""
import argparse
import dis
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_archives import make_carchive, make_pyz, make_zip
from test_release_integration import labeled
from test_releases import Code, pyc as legacy_pyc

CASES = {
    'shadowed_super': 'def factory():\n class C:\n  def method(self, super):\n   return super()\n return C\n',
    'nested_global_read': 'def outer(manager):\n shadow = 1\n def inner():\n  global shadow\n  with manager:\n   use(shadow)\n return inner\n',
    'finally_match': 'def f(value):\n try:\n  match value:\n   case [item]: return item\n   case _: return None\n finally:\n  finish()\n',
    'with_match': 'def f(manager, value):\n with manager:\n  match value:\n   case [item]: use(item)\n   case _: use(None)\n',
    'with_comprehension': 'def f(manager, values):\n with manager:\n  return [item + 1 for item in values]\n',
    'finally_generator_match': 'def f(value):\n try:\n  match value:\n   case [item]: yield item\n   case _: yield None\n finally:\n  finish()\n',
    'generic_with': 'def f[T](manager, value: T):\n with manager:\n  return value\n',
    'generic_finally': 'def f[T](value: T):\n try:\n  return value\n finally:\n  finish()\n',
    'async_with_match': 'async def f(manager, value):\n async with manager:\n  match value:\n   case [item]: use(item)\n   case _: use(None)\n',
    'async_for_match': 'async def f(values):\n async for value in values:\n  match value:\n   case [item]: use(item)\n   case _: use(None)\n',
    'group_alias': 'def f():\n try:\n  action()\n except* ValueError as error:\n  record(error)\n',
}
REFUSALS = {
    'finally_group': 'def f():\n try:\n  try:\n   action()\n  except* ValueError as error:\n   record(error)\n finally:\n  finish()\n',
    'with_group': 'def f(manager):\n with manager:\n  try:\n   action()\n  except* ValueError:\n   record()\n',
    'group_with': 'def f(manager):\n try:\n  action()\n except* ValueError:\n  with manager:\n   record()\n',
}
REGRESSIONS = {
    'capture_guard': 'def f(value, flag):\n match value:\n  case 7:\n   result = 1\n  case captured if flag:\n   result = 2\n return result\n',
    'irrefutable_or': 'def f(value):\n match value:\n  case [picked] | picked:\n   return picked\n',
    'or_as_guard': 'def f(value):\n match value:\n  case (7 | 8 | 9) as picked if picked == value % 3:\n   result = 1\n return result, picked\n',
    'shared_with_return': 'def f(flag, manager, value):\n if flag:\n  with manager:\n   value = fetch()\n return value\n',
    'two_with_return': 'def f(manager, other):\n with manager:\n  value = fetch()\n if value is None:\n  with other:\n   value = fetch()\n return value, other\n',
    'dead_free': 'def outer():\n captured = 9\n def inner():\n  if False:\n   captured\n  return None\n return inner\n',
    'handler_break_with': 'def f(manager, values):\n with manager:\n  for value in values:\n   try:\n    consume(value)\n   except ValueError:\n    report(value)\n    break\n return values\n',
    'branch_return_with': 'def f(flag, manager):\n with manager:\n  if flag:\n   value = left()\n  else:\n   value = right()\n  return finish(value) if not check(value) else None\n',
}


def invoke(command, expected=0, timeout=30):
    result = subprocess.run([str(v) for v in command], capture_output=True, text=True, timeout=timeout)
    if result.returncode != expected:
        raise AssertionError((command, result.returncode, result.stdout, result.stderr))
    return result


def serialize(code):
    return importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path)
    parser.add_argument('--console', required=True, type=Path)
    parser.add_argument('--work', required=True, type=Path)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    originals, raw_members, rows = {}, [], []
    sources = dict(CASES)
    if sys.version_info[:2] == (3, 11):
        sources['finally_group'] = REFUSALS['finally_group']
    for name, relative in (
        ('loader', 'fixtures/src/p8/loader_like.py'),
        ('async_comprehension', 'fixtures/src/p9b/async_comp.py'),
        ('long_tail', 'tail/src/branching_defaults.py'),
    ):
        sources[name] = (HERE / relative).read_bytes()
    for name, source in sources.items():
        if name.startswith('generic_') and sys.version_info < (3, 12):
            continue
        if name == 'group_alias' and sys.version_info < (3, 11):
            continue
        code = compile(source, '<final-' + name + '>', 'exec', dont_inherit=True)
        original = args.work / (name + '.pyc')
        original.write_bytes(serialize(code))
        output = original.with_suffix('.py')
        result = invoke([args.driver, original, output], timeout=3)
        unit = json.loads(result.stdout)
        comparison = oracle.compare_paths(original, output)
        if not unit['complete'] or comparison['status'] != 'verified':
            raise AssertionError((name, unit, comparison))
        originals[name] = original
        raw_members.append((name, 0, marshal.dumps(code)))
        rows.append({'name': name, 'objects': unit['structured'], 'status': 'verified'})
    rejected = 0
    if sys.version_info >= (3, 11):
        for name, source in REFUSALS.items():
            if name in originals:
                continue
            original = args.work / (name + '.pyc')
            original.write_bytes(serialize(compile(source, '<refused-' + name + '>', 'exec', dont_inherit=True)))
            output = original.with_suffix('.py')
            result = invoke([args.driver, original, output], expected=2, timeout=3)
            unit = json.loads(result.stdout)
            if unit['complete'] or unit['failed'] or not any(c['reason'] for c in unit['code_objects'] if c['outcome'] == 'fallback'):
                raise AssertionError((name, unit))
            if oracle.compare_paths(original, output, unit=unit)['status'] != 'incomplete':
                raise AssertionError('refused composition lost partial equivalence')
            rejected += 1
    # Mutated compiler output is only handed to the native parser.
    code = compile(CASES['with_match'], '<with-mutation>', 'exec', dont_inherit=True)
    child = next(v for v in code.co_consts if type(v) is types.CodeType)
    at = next(i.offset for i in dis.get_instructions(child) if i.opname == 'WITH_EXCEPT_START')
    raw = bytearray(child.co_code)
    raw[at:at + 2] = bytes((dis.opmap['NOP'], 0))
    changed = code.replace(co_consts=tuple(child.replace(co_code=bytes(raw)) if v is child else v for v in code.co_consts))
    broken = args.work / 'bad-suppression.pyc'
    broken.write_bytes(serialize(changed))
    result = subprocess.run([str(args.driver), str(broken), str(broken.with_suffix('.py'))], capture_output=True, text=True, timeout=3)
    if result.returncode not in (1, 2) or json.loads(result.stdout)['complete']:
        raise AssertionError('malformed suppression published')
    rejected += 1
    regressions = []
    for name, source in REGRESSIONS.items():
        original = args.work / (name + '.pyc')
        original.write_bytes(serialize(compile(source, '<regression-' + name + '>', 'exec', dont_inherit=True)))
        output = original.with_suffix('.py')
        result = subprocess.run([str(args.driver), str(original), str(output)], capture_output=True, text=True, timeout=3)
        if result.returncode not in (0, 2):
            raise AssertionError((name, result.returncode, result.stderr))
        unit = json.loads(result.stdout)
        comparison = oracle.compare_paths(original, output, unit=unit)
        if comparison['status'] != ('verified' if unit['complete'] else 'incomplete') or unit['failed']:
            raise AssertionError((name, unit, comparison))
        regressions.append({'name': name, 'complete': unit['complete'], 'status': comparison['status']})
    # The 3.9 protocol uses byte offsets and the six-slot legacy handler.
    # These hand-authored release probes have no matching interpreter here.
    legacy = []
    for name, body, constants, names, stack in (
        ('with', [('LOAD_NAME', 0), ('SETUP_WITH', 'handler'), ('STORE_NAME', 1), ('LOAD_NAME', 1), ('STORE_NAME', 2),
                  'POP_BLOCK', ('LOAD_CONST', 0), 'DUP_TOP', 'DUP_TOP', ('CALL_FUNCTION', 3), 'POP_TOP',
                  ('LOAD_CONST', 0), 'RETURN_VALUE', 'handler:', 'WITH_EXCEPT_START', ('POP_JUMP_IF_TRUE', 'suppressed'),
                  ('RERAISE', 0), 'suppressed:', 'POP_TOP', 'POP_TOP', 'POP_TOP', 'POP_EXCEPT', 'POP_TOP',
                  ('LOAD_CONST', 0), 'RETURN_VALUE'], (None,), ('manager', 'value', 'answer'), 8),
        ('finally', [('SETUP_FINALLY', 'handler'), ('LOAD_NAME', 0), ('STORE_NAME', 1), 'POP_BLOCK',
                     ('LOAD_NAME', 2), ('CALL_FUNCTION', 0), 'POP_TOP', ('LOAD_CONST', 0), 'RETURN_VALUE',
                     'handler:', ('LOAD_NAME', 2), ('CALL_FUNCTION', 0), 'POP_TOP', ('RERAISE', 0)],
                    (None,), ('value', 'answer', 'finish'), 7),
    ):
        data = bytearray(labeled(9, body))
        setup = 2 if name == 'with' else 0
        data[setup + 1] -= setup + 2
        path = args.work / ('legacy39-' + name + '.pyc')
        path.write_bytes(legacy_pyc(9, Code(9, bytes(data), consts=constants, names=names, stack=stack)))
        output = path.with_suffix('.py')
        result = invoke([args.driver, path, output], timeout=3)
        if not json.loads(result.stdout)['complete'] or name not in output.read_text():
            raise AssertionError('legacy cleanup presentation refused')
        compile(output.read_bytes(), '<presentation-only>', 'exec', dont_inherit=True)
        legacy.append({'release': '3.9', 'name': name, 'status': 'not checked'})
    pyz = make_pyz(raw_members)
    archives = {
        'all.zip': make_zip([(name + '.pyc', path.read_bytes()) for name, path in originals.items()]),
        'all.pyz': pyz,
        'all.pkg': make_carchive([('PYZ-00.pyz', 'z', pyz, True)]),
    }
    for name, data in archives.items():
        (args.work / name).write_bytes(data)
    directory = args.work / 'input-tree'
    directory.mkdir(exist_ok=True)
    for name, path in originals.items():
        (directory / (name + '.pyc')).write_bytes(path.read_bytes())
    batches = []
    for name in list(archives) + ['input-tree']:
        output = args.work / (name + '-out')
        invoke([args.console, args.work / name, '--output', output])
        report = json.loads((output / 'report.json').read_text())
        if len(report['units']) != len(originals) or report['failed_units']:
            raise AssertionError((name, report))
        for row in report['units']:
            source = output / row['output']
            original = originals[source.stem]
            if oracle.compare_paths(original, source)['status'] != 'verified':
                raise AssertionError((name, source))
        batches.append({'format': name, 'verified_modules': len(originals)})
    result = {'interpreter': oracle.fingerprint(), 'fixtures': rows, 'batches': batches,
              'refusals': rejected, 'legacy': legacy, 'regressions': regressions}
    (args.work / 'report.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(result))
    return 0


if __name__ == '__main__':
    sys.exit(main())

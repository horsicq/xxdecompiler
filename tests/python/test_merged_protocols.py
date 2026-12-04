# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only match/type/generator integration and legacy handler probes."""
import argparse
import dis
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
from test_releases import Code, pyc
from test_release_integration import labeled


def invoke(driver, work, name, data):
    compiled, output = work / (name + '.pyc'), work / (name + '.py')
    compiled.write_bytes(data)
    process = subprocess.run([str(driver), str(compiled), str(output)], capture_output=True, text=True, timeout=15)
    if process.returncode not in (0, 1, 2):
        raise AssertionError((name, process.returncode, process.stderr))
    unit = json.loads(process.stdout)
    return process.returncode, unit, compiled, output


def serialize(code):
    return importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code)


def legacy_handler(minor, broken=False):
    rows = [('SETUP_FINALLY', 'handler'), ('LOAD_NAME', 0), ('STORE_NAME', 1), 'NOP' if broken else 'POP_BLOCK',
            ('JUMP_FORWARD', 'end'), 'handler:', 'DUP_TOP', ('LOAD_NAME', 2)]
    rows += [('COMPARE_OP', 10), ('POP_JUMP_IF_FALSE', 'rereraise')] if minor == 8 else [('JUMP_IF_NOT_EXC_MATCH', 'rereraise')]
    rows += ['POP_TOP', 'POP_TOP', 'POP_TOP', ('LOAD_CONST', 0), ('STORE_NAME', 1), 'POP_EXCEPT',
             ('JUMP_FORWARD', 'end'), 'rereraise:', 'END_FINALLY' if minor == 8 else ('RERAISE', 0),
             'end:', ('LOAD_CONST', 1), 'RETURN_VALUE']
    raw = bytearray(labeled(minor, rows))
    # The shared label helper treats only SETUP_LOOP as relative. SETUP_FINALLY
    # also measures its byte displacement from the following word.
    raw[1] -= 2
    return Code(minor, bytes(raw), consts=(42, None), names=('value', 'result', 'ValueError'), stack=8)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    args.driver = args.driver.resolve()
    args.work.mkdir(parents=True, exist_ok=True)
    release = 'py%d%d' % sys.version_info[:2]
    rows, refused = [], 0
    continuation_checks = 0
    # Compile our own loop-exit experiments, including an explicit pass that
    # must survive removal of the compiler's separate unprotected NOP marker.
    base = ('def consume(values, box):\n try:\n  for item in values:\n   box.push(item)\n'
            ' except LookupError:\n  return 1\n')
    for index, suffix in enumerate((' return box\n', ' else:\n  pass\n  return box\n')):
        code = compile(base + suffix, '<loop-continuation>', 'exec', dont_inherit=True)
        rc, unit, compiled, output = invoke(args.driver, args.work, 'loop-continuation%d' % index, serialize(code))
        comparison = oracle.compare_paths(compiled, output)
        if rc or comparison['status'] != 'verified':
            raise AssertionError(('loop continuation', index, unit, comparison))
        continuation_checks += 1
    sources = sorted((HERE / 'merged/src').glob('*.py'))
    if {p.stem for p in sources} != {'generator_match', 'generator_try_match', 'try_match',
                                    'generic_generator', 'generic_generator_try', 'generic_try'}:
        raise AssertionError('merged fixture set differs')
    for source in sources:
        if source.stem.startswith('generic') and sys.version_info < (3, 12):
            continue
        code = compile(source.read_bytes(), source.name, 'exec', dont_inherit=True)
        rc, unit, compiled, output = invoke(args.driver, args.work, source.stem, serialize(code))
        comparison = oracle.compare_paths(compiled, output)
        if rc or comparison['status'] != 'verified':
            raise AssertionError((source.name, unit, comparison))
        expected = HERE / 'merged/expected' / release / source.name
        if args.update_snapshots:
            expected.parent.mkdir(parents=True, exist_ok=True)
            expected.write_bytes(output.read_bytes())
        elif expected.read_bytes() != output.read_bytes():
            raise AssertionError('snapshot differs: ' + str(expected))
        rows.append({'name': source.name, 'objects': unit['structured'], 'status': 'verified'})
        if source.stem == 'generator_try_match':
            child = next(c for c in code.co_consts if type(c) is types.CodeType)
            for instruction in dis.get_instructions(child):
                if instruction.opname not in ('POP_EXCEPT', 'UNPACK_SEQUENCE'):
                    continue
                raw = bytearray(child.co_code)
                raw[instruction.offset:instruction.offset + 2] = bytes((dis.opmap['NOP'], 0))
                changed = code.replace(co_consts=tuple(child.replace(co_code=bytes(raw)) if c is child else c for c in code.co_consts))
                rc, unit, _, _ = invoke(args.driver, args.work, 'bad-' + str(instruction.offset), serialize(changed))
                if rc == 0 or any(c['outcome'] == 'structured' and c['qualified_name'] == child.co_name for c in unit['code_objects']):
                    raise AssertionError('unproven combined protocol published as structured')
                refused += 1
    legacy = []
    for minor in (8, 9):
        code = legacy_handler(minor)
        rc, unit, _, output = invoke(args.driver, args.work, 'legacy%d' % minor, pyc(minor, code))
        expected = 'try:\n    result = value\nexcept ValueError:\n    result = 42\n'
        if rc or not unit['complete'] or output.read_text() != expected:
            raise AssertionError((minor, unit, output.read_text()))
        # This only checks presentation. Neither release has an interpreter.
        legacy.append({'release': '3.%d' % minor, 'status': 'not checked', 'complete': True})
        # Omit the protected block's normal exit while retaining its handler.
        rc, unit, _, _ = invoke(args.driver, args.work, 'bad-block%d' % minor, pyc(minor, legacy_handler(minor, broken=True)))
        if rc == 0:
            raise AssertionError('missing legacy POP_BLOCK published as structured')
        refused += 1
    result = {'interpreter': oracle.fingerprint(), 'fixtures': rows, 'verified': len(rows),
              'objects': sum(row['objects'] for row in rows), 'refused_mutations': refused,
              'loop_continuation_checks': continuation_checks, 'legacy': legacy}
    (args.work / 'report.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(result))
    return 0


if __name__ == '__main__':
    sys.exit(main())

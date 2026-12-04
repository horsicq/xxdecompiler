# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original shape regressions, compile-only. Never execute fixtures or outputs."""
import argparse
import dis
import importlib.util
import json
import marshal
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle


def check(source, name, args, distinct_prefix=False):
    code = compile(source, '<original-' + name + '>', 'exec', dont_inherit=True, optimize=0)
    if distinct_prefix:
        child = code.co_consts[0]
        instructions = list(dis.get_instructions(child))
        copy = next(i for i in instructions if i.opname in ('COPY', 'DUP_TOP'))
        raw = bytearray(child.co_code)
        raw[copy.offset:copy.offset + 2] = bytes((dis.opmap['LOAD_CONST'], 0))
        child = child.replace(co_code=bytes(raw))
        code = code.replace(co_consts=(child,) + code.co_consts[1:])
    pyc, output = args.work / (name + '.pyc'), args.work / (name + '.py')
    pyc.write_bytes(importlib.util.MAGIC_NUMBER + struct.pack('<III', 0, 0, 0) + marshal.dumps(code))
    proc = subprocess.run([args.driver, str(pyc), str(output)], capture_output=True, timeout=30)
    assert proc.returncode in (0, 2), proc.stderr
    unit = json.loads(proc.stdout)
    if unit['structured']:
        comparison = oracle.compare_paths(pyc, output, unit=unit)
        assert comparison['status'] in ('verified', 'incomplete'), comparison
        assert sum(o['status'] == 'verified' for o in comparison['code_objects']) == unit['structured']
    else:
        compile(output.read_bytes(), '<opaque>', 'exec', dont_inherit=True)
    return unit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True)
    parser.add_argument('--work', type=Path, required=True)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    results = {}
    for name in ('chained_unpack', 'protected_latch'):
        unit = check((HERE / 'corpus_shapes/src' / (name + '.py')).read_bytes(), name, args)
        if name == 'chained_unpack':
            assert unit['complete'] and unit['structured'] == 7, unit
        elif sys.version_info[:2] >= (3, 12):
            assert not unit['complete'] and any('conditional loop latch crosses a protected suite' in o['reason']
                                               for o in unit['code_objects']), unit
        results[name] = unit
    # Keep a distinct pending expression closed. Treating every live stack
    # prefix as another assignment target would duplicate/reorder its effect.
    unit = check('def build(provider, sink):\n    return sink((left := provider()), provider())\n', 'independent_values', args)
    assert unit['complete'], unit
    results['independent_values'] = unit
    unit = check('def build(provider):\n    whole = left, right = provider()\n',
                 'distinct_pending_value', args, distinct_prefix=True)
    assert not unit['complete'], unit
    results['distinct_pending_value'] = unit
    # The existing 1024-target bound still applies after chain integration.
    names = ', '.join('item%d' % i for i in range(1025))
    unit = check('def large(provider):\n    whole = ' + names + ' = provider()\n', 'target_limit', args)
    assert not unit['complete'], unit
    results['target_limit'] = unit
    (args.work / 'report.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
    print(json.dumps({k: {n: v[n] for n in ('complete','structured','fallback','failed')}
                      for k,v in results.items()}, sort_keys=True))
    return 0


if __name__ == '__main__':
    sys.exit(main())

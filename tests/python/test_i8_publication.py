# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K60/R5 composition: printed imports justify inline calls."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).parent))
import compare_code as oracle
import test_314_round2 as helpers


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', required=True, type=Path)
    parser.add_argument('--work', required=True, type=Path)
    parser.add_argument('--baseline', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    cases = [
        ('module_import', 'import math\nchosen = lambda a,b,c: ((None or math.floor)(a) and b) or c\n', '<lambda>', True),
        ('aliased_import', 'import math as m\nchosen = lambda a,b,c: ((None or m.floor)(a) and b) or c\n', '<lambda>', True),
        ('class_import', 'import math\nclass Holder:\n chosen = lambda a,b,c: ((None or math.floor)(a) and b) or c\n', 'Holder.<lambda>', True),
        ('parameter_call', 'chosen = lambda a,b,c,obj: ((None or obj.work)(a) and b) or c\n', '<lambda>', False),
        ('unbound_global', 'chosen = lambda a,b,c: ((None or math.floor)(a) and b) or c\n', '<lambda>', False),
        ('local_import', 'def outer():\n import math\n return lambda a,b,c: ((None or math.floor)(a) and b) or c\n', 'outer.<locals>.<lambda>', False),
        ('branch_budget', 'def f(x):\n' + ''.join(' if x < %d:\n  x = x + %d\n' % (i, i) for i in range(64)) + ' return x\n', 'f', True),
    ]
    rows = []
    for name, text, target, admitted in cases:
        code = compile(text, name, 'exec', dont_inherit=True, optimize=0)
        pyc, source = args.work / (name + '.pyc'), args.work / (name + '.py')
        pyc.write_bytes(helpers.pyc_bytes(code))
        budget = 1400000 if name == 'branch_budget' else None
        command = [str(args.driver.resolve()), str(pyc), str(source)] + ([str(budget)] if budget else [])
        proc = subprocess.run(command,
                              capture_output=True, timeout=60,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        compile(source.read_bytes(), name, 'exec', dont_inherit=True, optimize=0)
        result = oracle.compare_paths(pyc, source, unit=unit)
        assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
        assert unit['structured'] == sum(o['status'] == 'verified' for o in result['code_objects']), (name, unit, result)
        obj = next(o for o in unit['code_objects'] if o['qualified_name'] == target)
        assert not unit['failed']
        if admitted and not args.baseline:
            assert unit['complete'] and obj['outcome'] == 'structured', (name, unit)
        elif not admitted:
            assert obj['outcome'] == 'fallback' and obj['reason'], (name, unit)
        row = dict(name=name, target=target, expected_admission=admitted,
                   outcome=obj['outcome'], reason=obj['reason'], budget=budget, unit=unit, comparison=result)
        (args.work / (name + '.result.json')).write_text(json.dumps(row, indent=2)+'\n')
        rows.append(row)
    (args.work / 'summary.json').write_text(json.dumps(rows, indent=2)+'\n')
    print('I8 publication:', len(rows), 'compile-only inputs,',
          sum(r['outcome'] == 'structured' for r in rows), 'structured target bodies')


if __name__ == '__main__':
    main()

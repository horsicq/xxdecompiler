# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only one-fact cases for independent lambda source roots."""
import ast
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import types

import compare_code as oracle


def tree(code):
    yield code
    for item in code.co_consts:
        if type(item) is types.CodeType:
            yield from tree(item)


def run_cases(driver, work, mutate):
    work.mkdir(parents=True, exist_ok=True)
    text = (Path(__file__).parent / 'k61/src/expressions.py').read_text()
    results, problems = [], []
    for node in ast.parse(text).body:
        if not isinstance(node, ast.Assign) or not isinstance(node.value, ast.Lambda):
            continue
        name = node.targets[0].id
        source = ast.get_source_segment(text, node)
        for nested in (False, True):
            body = ('def outer():\n    ' + source) if nested else source
            module = compile(body, '<k61-expression>', 'exec', dont_inherit=True)
            target = next(c for c in tree(module) if c.co_name == '<lambda>')
            for number, (case, changed) in enumerate(mutate(target)):
                stem = work / ('%s-%d-%d' % (name, nested, number))
                payload = importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(module)
                if sys.version_info >= (3, 14):
                    # Preserve the compiled locals-plus parameter-kind bits.
                    for old, new in ((target.co_code, changed.co_code),
                                     (target.co_exceptiontable, changed.co_exceptiontable)):
                        if old == new:
                            continue
                        patterns = [bytes([kind]) + len(old).to_bytes(4, 'little') + old for kind in (0x73, 0xf3)]
                        found = [p for p in patterns if payload.count(p)]
                        assert len(found) == 1 and payload.count(found[0]) == 1
                        payload = payload.replace(found[0], found[0][:1] + len(new).to_bytes(4, 'little') + new)
                else:
                    def replace(code):
                        if code is target:
                            return changed
                        return code.replace(co_consts=tuple(replace(x) if type(x) is types.CodeType else x for x in code.co_consts))
                    payload = importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(replace(module))
                pyc, output = stem.with_suffix('.pyc'), stem.with_suffix('.py')
                pyc.write_bytes(payload)
                process = subprocess.run([str(driver.resolve()), str(pyc), str(output)], capture_output=True,
                                         timeout=120, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0x08000000))
                if process.returncode not in (0, 2):
                    problems.append(stem.name + ': driver exit ' + str(process.returncode))
                    continue
                unit = json.loads(process.stdout)
                comparison = oracle.compare_paths(pyc, output, unit=unit)
                damaged = case != 'control' and unit['failed'] and not unit['structured']
                verified = sum(x['status'] == 'verified' for x in comparison['code_objects'])
                if not damaged and (comparison['status'] not in ('verified', 'incomplete') or verified != unit['structured'] or unit['failed']):
                    problems.append(stem.name + ': ' + str(comparison.get('reason')))
                obj = next(x for x in unit['code_objects'] if x['qualified_name'].endswith('<lambda>'))
                if case == 'control' and obj['outcome'] != 'structured':
                    problems.append(stem.name + ' control lost: ' + obj['reason'])
                results.append(dict(function=name, nested=nested, case=case, outcome=obj['outcome'], reason=obj['reason']))
    (work / 'summary.json').write_text(json.dumps(dict(cases=results, problems=problems), indent=2) + '\n')
    return results, problems

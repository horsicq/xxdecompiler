# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K51 metadata counterexamples, compiled and compared without execution."""
import argparse
import json
from pathlib import Path
import sys
import types

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_k40_legacy as support


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    shapes = [
        ('lambda', 'value = lambda a,b,c: b if a else c\n', '<lambda>'),
        ('loop', 'def f(flag,items):\n    if flag:\n        for item in items:\n            if item:\n                return item\n    else:\n        return None\n    return flag\n', 'f'),
    ]
    if sys.version_info[1] >= 7:
        shapes.append(('chain', 'def f(a,b,c):\n    if not a < b < c:\n        use(b)\n    return a\n', 'f'))
    rows = []
    for shape, source, name in shapes:
        root = support.module(source)
        body = support.child(root, name)
        variants = [
            ('control', {}),
            ('stack-plus-one', {'co_stacksize': body.co_stacksize + 1}),
            ('unused-const', {'co_consts': body.co_consts + ('unused-r2',)}),
            ('unused-name', {'co_names': body.co_names + ('unused_r2',)}),
            ('unused-local', {'co_varnames': body.co_varnames + ('unused_r2',), 'co_nlocals': body.co_nlocals + 1}),
            ('extra-flag', {'co_flags': body.co_flags | 0x100000}),
            ('line-offset', {'co_firstlineno': body.co_firstlineno + 8}),
        ]
        original = support.decode(body)
        changed = [list(row) for row in original]
        at = next(i for i, row in enumerate(changed) if row[0] == 'LOAD_FAST')
        changed[at][1] = (changed[at][1] + 1) % body.co_nlocals
        variants.append(('different-local-operand', {'co_code': support.assemble(changed)}))
        changed = [list(row) for row in original]
        at = next(i for i, row in enumerate(changed) if row[0] == 'POP_JUMP_IF_FALSE')
        changed[at][0] = 'POP_JUMP_IF_TRUE'
        variants.append(('inverted-jump-kind', {'co_code': support.assemble(changed)}))
        if shape == 'chain':
            changed = [list(row) for row in original]
            at = next(i for i, row in enumerate(changed) if row[0] == 'COMPARE_OP')
            changed[at][1] = 1 if changed[at][1] != 1 else 0
            variants.append(('different-comparison', {'co_code': support.assemble(changed)}))
        for variant, fields in variants:
            label = shape + '-' + variant
            code = support.with_child(root, name, support.changed(body, **fields))
            pyc, output = args.work / (label + '.pyc'), args.work / (label + '.py')
            support.write_pyc(pyc, code)
            unit = support.run(args.driver, pyc, output)
            result = support.verdict(code, unit, output)
            row = dict(case=label, unit=unit, comparison=result)
            rows.append(row)
            (args.work / 'results.json').write_text(json.dumps(rows, indent=2) + '\n')
            assert result['status'] in ('verified', 'incomplete'), row
            assert sum(obj['status'] == 'verified' for obj in result['code_objects']) == unit['structured'], row
            entry = support.entry(unit, name)
            matching = variant in ('control', 'line-offset', 'different-local-operand', 'different-comparison')
            matching |= variant == 'inverted-jump-kind' and shape != 'chain'
            if matching:
                assert unit['complete'] and result['status'] == 'verified', row
            else:
                assert entry['outcome'] in ('fallback', 'failed') and entry['reason'], row
    root = support.module('pair = consume(\n    lambda a,b: 1 if a else b,\n    lambda a,b: 2 if a else b,\n)\n')
    indices = [i for i, value in enumerate(root.co_consts) if isinstance(value, types.CodeType)]
    assert len(indices) == 2
    second = root.co_consts[indices[1]]
    constants = tuple(1 if type(value) is int and value == 2 else value for value in second.co_consts)
    assert constants != second.co_consts
    pool = list(root.co_consts)
    pool[indices[1]] = support.changed(second, co_consts=constants)
    for label, code, matching in [('siblings-distinct-constants', root, True),
                                  ('siblings-equal-constants', support.changed(root, co_consts=tuple(pool)), False)]:
        pyc, output = args.work / (label + '.pyc'), args.work / (label + '.py')
        support.write_pyc(pyc, code)
        unit = support.run(args.driver, pyc, output)
        result = support.verdict(code, unit, output)
        row = dict(case=label, unit=unit, comparison=result)
        rows.append(row)
        (args.work / 'results.json').write_text(json.dumps(rows, indent=2) + '\n')
        assert result['status'] in ('verified', 'incomplete'), row
        assert sum(obj['status'] == 'verified' for obj in result['code_objects']) == unit['structured'], row
        if matching:
            assert unit['complete'] and result['status'] == 'verified', row
        else:
            children = [obj for obj in unit['code_objects'] if obj['qualified_name'].endswith('<lambda>')]
            assert len(children) == 2 and all(obj['outcome'] == 'fallback' and obj['reason'] for obj in children), row
    root = support.module('def make(seed):\n    return lambda flag,a: combine(a,seed) if flag else seed\n')
    parent = support.child(root, 'make')
    child = support.child(parent, '<lambda>')
    assert child.co_freevars == ('seed',)
    variants = [
        ('nested-control', root, True),
        ('nested-stack-plus-one', support.with_child(root, 'make', support.with_child(parent, '<lambda>',
            support.changed(child, co_stacksize=child.co_stacksize + 1))), False),
        ('nested-freevar-renamed', support.with_child(root, 'make', support.with_child(parent, '<lambda>',
            support.changed(child, co_freevars=('other',)))), False),
    ]
    for label, code, matching in variants:
        pyc, output = args.work / (label + '.pyc'), args.work / (label + '.py')
        support.write_pyc(pyc, code)
        unit = support.run(args.driver, pyc, output)
        result = support.verdict(code, unit, output)
        row = dict(case=label, unit=unit, comparison=result)
        rows.append(row)
        (args.work / 'results.json').write_text(json.dumps(rows, indent=2) + '\n')
        assert result['status'] in ('verified', 'incomplete'), row
        assert sum(obj['status'] == 'verified' for obj in result['code_objects']) == unit['structured'], row
        if matching:
            assert unit['complete'] and result['status'] == 'verified', row
        else:
            entry = support.entry(unit, '<lambda>')
            assert entry['outcome'] in ('fallback', 'failed') and entry['reason'], row
    print(json.dumps(dict(release='%d.%d' % sys.version_info[:2], cases=len(rows))))


if __name__ == '__main__':
    main()

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only legacy decisions, cyclic joins and malformed proof controls."""
import argparse
import json
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_k40_legacy as support

HERE = Path(__file__).resolve().parent


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--no-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows = []

    def check(label, root, refused=None):
        pyc = a.work / (label + '.pyc')
        output = a.work / (label + '.py')
        support.write_pyc(pyc, root)
        unit = support.run(a.driver, pyc, output)
        result = support.verdict(root, unit, output)
        row = dict(case=label, unit=unit, comparison=result)
        rows.append(row)
        (a.work / 'results.json').write_text(json.dumps(rows, indent=2) + '\n')
        assert result['status'] in ('verified', 'incomplete'), row
        assert sum(o['status'] == 'verified' for o in result['code_objects']) == unit['structured'], row
        if refused:
            entry = support.entry(unit, refused)
            assert entry['outcome'] in ('fallback', 'failed') and entry['reason'], row
        else:
            assert unit['complete'] and result['status'] == 'verified', row
        return output

    for source in sorted((HERE / 'k51/sources').glob('*.py')):
        if source.stem == 'negated_chains' and sys.version_info[1] == 6:
            continue
        root = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
        output = check(source.stem, root)
        if not a.no_snapshots:
            assert output.read_bytes() == (HERE / 'k51/expected' / tag / source.name).read_bytes(), (tag, source)

    root = support.module('value = lambda a,b,c,d: left(c) if a + b else right(d)\n')
    f = support.child(root, '<lambda>')
    check('lambda-control', root)
    original = support.decode(f)
    changed = [list(r) for r in original]
    at = next(i for i, r in enumerate(changed) if r[0] == 'BINARY_ADD')
    changed[at] = ['INPLACE_ADD', 0, None]
    check('lambda-inplace-predicate', support.with_child(root, '<lambda>', support.recode(f, changed)), '<lambda>')
    changed = [list(r) for r in original]
    first = next(i for i, r in enumerate(changed) if r[0] == 'POP_JUMP_IF_FALSE')
    changed[first] = ['JUMP_IF_FALSE_OR_POP', 0, changed[first][2]]
    check('lambda-retained-test-value', support.with_child(root, '<lambda>', support.recode(f, changed)), '<lambda>')
    root = support.module('value = lambda a,b,c: b if a else c\n')
    f = support.child(root, '<lambda>')
    original = support.decode(f)
    changed = [list(r) for r in original]
    changed[0] = ['LOAD_CONST', len(f.co_consts), None]
    check('lambda-literal-predicate', support.with_child(root, '<lambda>', support.recode(f, changed,
          co_consts=f.co_consts + (True,))), '<lambda>')
    long_source = ('value = lambda a,b,c: consume(\n'
                   + ''.join('    b,\n' for _ in range(130)) + ') if a else c\n')
    check('lambda-physical-line-limit', support.module(long_source), '<lambda>')
    # Exact boundary of the private one-line lambda proof. Sources are only
    # compiled, and the next larger shape must keep its named fallback.
    near = None
    for count in range(1, 140):
        candidate = support.module('value = lambda a,b,c: consume(' + ','.join(['b'] * count) + ') if a else c\n')
        if len(support.child(candidate, '<lambda>').co_code) <= 254:
            near = candidate
        else:
            check('lambda-byte-boundary', near)
            check('lambda-byte-boundary-plus-one', candidate, '<lambda>')
            break
    else:
        raise AssertionError('lambda proof boundary not found')
    root = support.module('value = lambda a,b,c: b if a is c else c\n')
    f = support.child(root, '<lambda>')
    changed = support.decode(f)
    at = next(i for i, r in enumerate(changed) if r[0] == 'POP_JUMP_IF_FALSE')
    changed[at][0] = 'POP_JUMP_IF_TRUE'
    check('lambda-inverted-identity-test', support.with_child(root, '<lambda>', support.recode(f, changed)), '<lambda>')
    if sys.version_info[1] >= 7:
        root = support.module('value = lambda a,b: a if () else b\n')
        f = support.child(root, '<lambda>')
        check('lambda-false-tuple-control', root)
        constants = tuple((1,) if type(v) is tuple and not v else v for v in f.co_consts)
        check('lambda-true-tuple-test', support.with_child(root, '<lambda>', support.changed(f, co_consts=constants)), '<lambda>')
    root = support.module('pair = consume(\n    lambda a,b,c: b if a else c,\n    lambda a,b,c: b if a else c,\n)\n')
    check('lambda-distinct-original-sibling-lines', root, '<lambda>')
    children = [i for i, v in enumerate(root.co_consts) if hasattr(v, 'co_code')]
    assert len(children) == 2, root.co_consts
    constants = list(root.co_consts)
    constants[children[1]] = support.changed(constants[children[1]],
        co_firstlineno=constants[children[0]].co_firstlineno)
    check('lambda-forged-sibling-lines', support.changed(root, co_consts=tuple(constants)), '<lambda>')
    check('lambda-type-distinct-siblings', support.module(
        'pair = consume(lambda a,b: a if False else b, lambda a,b: a if 0 else b)\n'))

    root = support.module('def f(flag,items):\n    if flag:\n        for item in items:\n            if item:\n                return item\n    else:\n        return None\n    return flag\n')
    f = support.child(root, 'f')
    check('cyclic-join-control', root)
    original = support.decode(f)
    changed = [list(r) for r in original]
    latch = next(i for i, r in enumerate(changed) if r[0] == 'JUMP_ABSOLUTE')
    changed[latch][2] += 1
    check('cyclic-join-interior-backedge', support.with_child(root, 'f', support.recode(f, changed)), 'f')
    if sys.version_info[1] < 8:
        changed = [list(r) for r in original]
        changed[latch][0] = 'CONTINUE_LOOP'
        check('cyclic-join-raw-continue-alias', support.with_child(root, 'f', support.recode(f, changed)), 'f')
    root = support.module('def f(early,flag,items):\n    if early:\n        return None\n    if flag:\n        for item in items:\n            if item:\n                return item\n    else:\n        return None\n    return flag\n')
    f = support.child(root, 'f')
    check('cyclic-join-prefix-control', root)
    changed = support.decode(f)
    first = next(i for i, r in enumerate(changed) if r[0] == 'POP_JUMP_IF_FALSE')
    entry = next(i for i, r in enumerate(changed) if r[0] == 'SETUP_LOOP') if sys.version_info[1] < 8 else next(
        i for i, r in enumerate(changed) if r[0] == 'LOAD_FAST' and f.co_varnames[r[1]] == 'items')
    changed[first][2] = entry
    check('cyclic-join-alternate-forward-entry', support.with_child(root, 'f', support.recode(f, changed)), 'f')

    if sys.version_info[1] >= 7:
        root = support.module('def f(a,b,c):\n    if not a < b < c:\n        use(b)\n    return a\n')
        f = support.child(root, 'f')
        check('negated-chain-control', root)
        original = support.decode(f)
        first = next(i for i, r in enumerate(original) if r[0] == 'POP_JUMP_IF_FALSE')
        cleanup = original[first][2]
        final = next(i for i in range(first + 1, cleanup) if original[i][0] == 'POP_JUMP_IF_TRUE')
        for label in ('cleanup-nop', 'stub-absolute-alias', 'stub-skips-failure', 'middle-rotation', 'final-enters-cleanup'):
            changed = [list(r) for r in original]
            if label == 'cleanup-nop': changed[cleanup] = ['NOP', 0, None]
            elif label == 'stub-absolute-alias': changed[final + 1][0] = 'JUMP_ABSOLUTE'
            elif label == 'stub-skips-failure': changed[final + 1][2] = changed[final][2]
            elif label == 'middle-rotation': changed[first - 2] = ['ROT_TWO', 0, None]
            else: changed[final][2] = cleanup
            check('negated-chain-' + label, support.with_child(root, 'f', support.recode(f, changed)), 'f')
        for delta in (-1, 1):
            check('negated-chain-stack-' + str(delta), support.with_child(root, 'f',
                  support.changed(f, co_stacksize=f.co_stacksize + delta)), 'f')
        if sys.version_info[1] == 9:
            root = support.module('def f(a,b,c):\n    if not a is b is c:\n        use(b)\n    return a\n')
            f = support.child(root, 'f')
            changed = support.decode(f)
            at = next(i for i, r in enumerate(changed) if r[0] == 'IS_OP')
            changed[at][1] = 2
            check('negated-chain-invalid-39-identity-flag', support.with_child(root, 'f', support.recode(f, changed)), 'f')

    print(json.dumps(dict(release=tag, cases=len(rows), verified=True)))


if __name__ == '__main__':
    main()

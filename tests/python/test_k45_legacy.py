# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only legacy test lifting and hand-built refusal controls."""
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
    a = p.parse_args(); a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows = []
    def check(label, root, name=None, equivalent=False):
        pyc = a.work / (label + '.pyc'); output = a.work / (label + '.py')
        support.write_pyc(pyc, root)
        unit = support.run(a.driver, pyc, output)
        result = support.verdict(root, unit, output)
        assert result['status'] in ('verified', 'incomplete'), (label, unit, result)
        assert sum(o['status'] == 'verified' for o in result['code_objects']) == unit['structured'], (label, result, unit)
        if name:
            outcome = support.entry(unit, name)['outcome']
            assert outcome in ('fallback', 'failed') or (equivalent and result['status'] == 'verified'), (label, unit)
            if outcome != 'structured': assert support.entry(unit, name)['reason'], (label, unit)
        else:
            assert unit['complete'] and result['status'] == 'verified', (label, unit, result)
        rows.append(dict(case=label, unit=unit, comparison=result))
        return output
    for source in sorted((HERE / 'k45/sources').glob('*.py')):
        root = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
        output = check(source.stem, root)
        expected = HERE / 'k45/expected' / tag / source.name
        assert output.read_bytes() == expected.read_bytes(), (tag, source, 'snapshot differs')
    root = support.module('def f(a, b, c):\n    if a < b < c:\n        use(b)\n    return c\n')
    f = support.child(root, 'f'); original = support.decode(f)
    if sys.version_info[1] >= 7:
        test = next(i for i, row in enumerate(original) if row[0] == 'POP_JUMP_IF_FALSE')
        cleanup = original[test][2]
        final = next(i for i in range(test + 1, cleanup) if original[i][0] == 'POP_JUMP_IF_FALSE')
        mutations = []
        changed = [list(r) for r in original]; changed[cleanup] = ['NOP', 0, None]
        mutations.append(('chain-missing-cleanup', changed))
        changed = [list(r) for r in original]; changed[cleanup + 1][2] = cleanup + 2
        mutations.append(('chain-wrong-cleanup-destination', changed))
        changed = [list(r) for r in original]; changed[final + 1][2] = original[final][2]
        mutations.append(('chain-wrong-success-destination', changed))
        changed = [list(r) for r in original]; changed[cleanup + 1][0] = 'JUMP_ABSOLUTE'
        mutations.append(('chain-absolute-forward-cleanup', changed))
        changed = [list(r) for r in original]; changed[final + 1][0] = 'JUMP_ABSOLUTE'
        mutations.append(('chain-absolute-forward-success', changed))
        changed = [list(r) for r in original]
        rotation = next(i for i, r in enumerate(changed) if r[0] == 'ROT_THREE')
        changed[rotation] = ['ROT_TWO', 0, None]
        mutations.append(('chain-wrong-middle-permutation', changed))
        for label, changed in mutations:
            check(label, support.with_child(root, 'f', support.recode(f, changed)), 'f')
        check('chain-stack-peak-short', support.with_child(root, 'f', support.changed(f, co_stacksize=f.co_stacksize - 1)), 'f')
        check('chain-stack-peak-extra', support.with_child(root, 'f', support.changed(f, co_stacksize=f.co_stacksize + 1)), 'f')
    root = support.module('def f(a, b):\n    while a and b:\n        a = step(a)\n    return a\n')
    f = support.child(root, 'f'); original = support.decode(f)
    tests = [i for i, row in enumerate(original) if row[0] == 'POP_JUMP_IF_FALSE']
    assert len(tests) == 2, original
    changed = [list(r) for r in original]; changed[tests[1]][2] = tests[1] + 1
    check('while-noop-test-control', support.with_child(root, 'f', support.recode(f, changed)), 'f', equivalent=True)
    changed = [list(r) for r in original]
    latch = next(i for i in range(tests[1] + 1, len(changed)) if changed[i][0] == 'JUMP_ABSOLUTE')
    changed[latch][2] = tests[0] + 1
    check('while-incomplete-test-latch', support.with_child(root, 'f', support.recode(f, changed)), 'f',
          equivalent=sys.version_info[1] >= 8)
    for slot,label in [(0,'first'),(1,'last')]:
        changed = [list(r) for r in original]
        changed[tests[slot]-1] = ['LOAD_CONST', len(f.co_consts), None]
        check('while-literal-'+label+'-test', support.with_child(root,'f',support.recode(f,changed,co_consts=f.co_consts+(True,))), 'f')
    if sys.version_info[1] >= 7:
        changed = [list(r) for r in original]; at = tests[0]
        changed.insert(at, ['UNARY_NOT',0,None])
        for row in changed:
            if row[2] is not None and row[2] >= at: row[2] += 1
        check('while-value-not-before-pop-test', support.with_child(root,'f',support.recode(f,changed)), 'f')
    root = support.module('def f(a, b, x, y):\n    return consume(x if a and b else y)\n')
    f = support.child(root, 'f'); original = support.decode(f)
    tests = [i for i, row in enumerate(original) if row[0] == 'POP_JUMP_IF_FALSE']
    assert len(tests) == 2, original
    changed = [list(r) for r in original]
    changed[tests[1]][2] = next(i for i, r in enumerate(changed) if r[0] == 'CALL_FUNCTION')
    check('value-test-enters-call-without-operand', support.with_child(root, 'f', support.recode(f, changed)), 'f')
    changed = [list(r) for r in original]; changed[tests[1]][2] = tests[0]
    check('value-test-backward-predicate-entry', support.with_child(root, 'f', support.recode(f, changed)), 'f')
    changed = [list(r) for r in original]
    changed[tests[0]-1] = ['LOAD_CONST',len(f.co_consts),None]
    check('value-literal-test',support.with_child(root,'f',support.recode(f,changed,co_consts=f.co_consts+(True,))), 'f')
    inplace = support.module('def f(a,b,c):\n    while a + b and c:\n        a = step(a)\n    return a\n')
    inf = support.child(inplace,'f'); changed = support.decode(inf)
    at = next(i for i,row in enumerate(changed) if row[0]=='BINARY_ADD')
    changed[at] = ['INPLACE_ADD',0,None]
    check('while-inplace-test-operand',support.with_child(inplace,'f',support.recode(inf,changed)), 'f')
    if sys.version_info[1] >= 8:
        root = support.module('def f(items, a, b):\n    for item in items:\n        while a and b:\n            a = step(a)\n    return a\n')
        f = support.child(root, 'f'); original = support.decode(f)
        latches = [i for i, row in enumerate(original) if row[0] == 'JUMP_ABSOLUTE']
        assert len(latches) == 2, original
        changed = [list(r) for r in original]; changed[latches[1]][2] = changed[latches[0]][2]
        check('nested-while-wrong-dead-latch', support.with_child(root, 'f', support.recode(f, changed)), 'f')
    # One physical output line would disable the entire 3.6 peephole pass.
    # The original has one argument per line, so its Boolean test was folded.
    root = support.module('def f(a, b, x, y):\n    result = consume(\n        x if a and b else y,\n'
                          + ''.join('        a,\n' for _ in range(121)) + '    )\n    return result\n')
    check('value-255-byte-line', root, 'f')
    if sys.version_info[1] == 6:
        f = support.child(root, 'f')
        check('value-255-byte-forged-line-table', support.with_child(root, 'f', support.changed(f, co_lnotab=b'')), 'f')
    root = support.module('def f(a, b):\n    while a and b:\n        consume(\n'
                          + ''.join('            a,\n' for _ in range(130)) + '        )\n    return a\n')
    check('while-255-byte-body-line', root, 'f', equivalent=True)
    if sys.version_info[1] >= 8:
        root = support.module('def f(items, a):\n    for item in items:\n        while a:\n            consume(\n'
                              + ''.join('                a,\n' for _ in range(130)) + '            )\n    return a\n')
        check('nested-while-255-byte-body-line', root, 'f')
    if sys.version_info[1] < 8:
        root = support.module('def f(a, b):\n    while a:\n        b()\n    return a\n')
        f = support.child(root, 'f'); changed = support.decode(f)
        latch = next(i for i, r in enumerate(changed) if r[0] == 'JUMP_ABSOLUTE')
        changed[latch][0] = 'CONTINUE_LOOP'
        check('while-raw-continue-loop-latch', support.with_child(root, 'f', support.recode(f, changed)), 'f')
    if sys.version_info[1] == 7:
        root = support.module('def f(items, a, c):\n    for item in items:\n        if a < item < c:\n            use(item)\n    return a\n')
        f = support.child(root, 'f'); changed = support.decode(f)
        test = next(i for i, r in enumerate(changed) if r[0] == 'POP_JUMP_IF_FALSE')
        cleanup = changed[test][2]; assert changed[cleanup][0] == 'POP_TOP'
        changed[cleanup + 1][0] = 'CONTINUE_LOOP'
        check('chain-raw-continue-loop-cleanup', support.with_child(root, 'f', support.recode(f, changed)), 'f')
    if sys.version_info[1] >= 7:
        root = support.module('def f(a,b,c,d):\n    while a < b < c and d:\n        a = step(a)\n    return a\n')
        f = support.child(root,'f'); changed = support.decode(f)
        first = next(i for i,row in enumerate(changed) if row[0]=='POP_JUMP_IF_FALSE')
        cleanup = changed[first][2]
        final = next(i for i in range(first+1,cleanup) if changed[i][0]=='POP_JUMP_IF_FALSE')
        failure = changed[final][2]
        changed[first] = ['JUMP_IF_FALSE_OR_POP',0,cleanup-1]
        changed[final] = ['JUMP_FORWARD',0,cleanup+1]
        changed[cleanup-1] = ['ROT_TWO',0,None]
        changed[cleanup+1] = ['POP_JUMP_IF_FALSE',0,failure]
        check('while-value-chain-in-jump-context',support.with_child(root,'f',support.recode(f,changed)), 'f')
    # __debug__ is compiled as a constant, including inside calls and comparisons.
    # Attribute spelling remains an ordinary runtime lookup.
    for label,source in [
            ('chain-debug-call', 'def f(a,c):\n    if a < b() < c:\n        use(a)\n    return c\n'),
            ('while-debug-call', 'def f(a):\n    while a and b():\n        a = step(a)\n    return a\n'),
            ('value-debug-call', 'def f(a,x,y):\n    return consume(x if a and b() else y)\n')]:
        root = support.module(source); f = support.child(root,'f')
        changed = support.changed(f,co_names=tuple('__debug__' if n=='b' else n for n in f.co_names))
        check(label,support.with_child(root,'f',changed),'f')
    root = support.module('def f(a,b,c):\n    if a < b < c:\n        use(a)\n    return c\n')
    f = support.child(root,'f')
    check('chain-debug-local',support.with_child(root,'f',support.changed(f,
          co_varnames=tuple('__debug__' if n=='b' else n for n in f.co_varnames))),'f')
    root = support.module('def f(a,c):\n    b = middle\n    if a < b < c:\n        use(a)\n    return c\n')
    f = support.child(root,'f')
    check('chain-debug-local-binding',support.with_child(root,'f',support.changed(f,
          co_varnames=tuple('__debug__' if n=='b' else n for n in f.co_varnames))),'f')
    root = support.module('def f(a,b,c):\n    global target\n    if a < b < c:\n        target = a\n    return c\n')
    f = support.child(root,'f')
    check('chain-debug-global-binding',support.with_child(root,'f',support.changed(f,
          co_names=tuple('__debug__' if n=='target' else n for n in f.co_names))),'f')
    root = support.module('def f(a,obj,c):\n    if a < obj.__debug__ < c:\n        use(a)\n    return c\n')
    check('chain-debug-attribute-control',root)
    (a.work / 'summary.json').write_text(json.dumps(rows, indent=2) + '\n')
    print(tag, len(rows), 'cases; zero structured mismatches; compile only')

if __name__ == '__main__':
    main()

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K48 compile-only fixtures and hand-mutated counterexamples (3.10-3.13).

Proofs covered: the table-order retry with factored copied tails and the
conditional-value spelling, negated first terms of statement conjunctions,
negated operands in the decision reducer, chained comparisons whose cleanup
copies a raise suffix or a loop latch, generator-expression filters through the
loop-body decision proof, canonical future-annotation text and nested tests
threaded past their arm's end jump. Every fixture must be complete, strictly
verified and equal to its snapshot; every mutation must be refused (fallback
with a reason) or verify strictly. Nothing is executed or imported: sources are
compiled, outputs are compared.
"""
import argparse
import collections
import json
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_proof_gaps import decode, recode, rebuild
from test_branches import write

MINOR = sys.version_info[1]


def function(module, name):
    for c in module.co_consts:
        if type(c) is types.CodeType:
            if c.co_name == name:
                return c
            found = function(c, name)
            if found is not None:
                return found
    return None


def replace_constant(code, old, new):
    """Replace one constant value everywhere in a code tree (same slot)."""
    consts = tuple(replace_constant(c, old, new) if type(c) is types.CodeType else (new if c == old and type(c) is type(old) else c)
                   for c in code.co_consts)
    return code.replace(co_consts=consts)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    counts = collections.Counter()
    rows = []

    def check(name, code, refused=None, snapshot=None, complete=False, allow_verified=False, forbidden=None):
        pyc = args.work/(name + '.pyc')
        output = args.work/(name + '.py')
        write(pyc, code)
        proc = subprocess.run([str(args.driver.resolve()), str(pyc), str(output)], capture_output=True, timeout=30,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        assert not unit['failed'], (name, unit)
        result = oracle.compare_paths(pyc, output, unit=unit)
        assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
        assert unit['structured'] == sum(r['status'] == 'verified' for r in result['code_objects']), (name, unit, result)
        assert all(o['reason'] for o in unit['code_objects'] if o['outcome'] == 'fallback'), (name, unit)
        if forbidden is not None:
            assert forbidden not in output.read_text(encoding='utf-8'), (name, 'forbidden text printed')
        if refused is not None:
            objects = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == refused]
            assert objects, (name, refused, unit)
            if allow_verified and all(o['outcome'] == 'structured' for o in objects):
                # The mutated program has another faithful spelling: the
                # invariant above already proved every structured object.
                counts['counterexamples_verified'] += 1
            else:
                assert all(o['outcome'] == 'fallback' for o in objects), (name, refused, unit)
                counts['counterexamples'] += 1
        elif snapshot or complete:
            assert unit['complete'] and result['status'] == 'verified', (name, unit, result)
            if snapshot:
                if args.update_snapshots:
                    snapshot.parent.mkdir(parents=True, exist_ok=True)
                    snapshot.write_bytes(output.read_bytes())
                assert output.read_bytes() == snapshot.read_bytes(), ('snapshot differs', name, tag)
            counts['fixtures' if snapshot else 'controls'] += 1
        counts['verified_objects'] += unit['structured']
        rows.append(dict(name=name, unit=unit, comparison=result))
        return unit

    seeds = {}
    for path in sorted((HERE/'k48/src').glob('*.py')):
        code = compile(path.read_bytes(), 'k48/' + path.name, 'exec', dont_inherit=True, optimize=0)
        seeds[path.stem] = code
        check(path.stem, code, snapshot=HERE/'k48/expected'/tag/path.name)

    # 1. Value spelling: the two arms store to attributes of different
    # objects, so the copied tails are not one join block and no conditional
    # value exists. (The other object keeps 3.13's static attributes intact.)
    def other_target(code):
        rows_ = decode(code)
        stores = [i for i, r in enumerate(rows_) if r['name'] == 'STORE_ATTR']
        load = rows_[stores[0] - 1]
        assert load['name'] == 'LOAD_FAST' and load['arg'] == 0, load
        load['arg'] = 1
        return recode(code, rows_)
    check('value_other_target', rebuild(seeds['value_tails'], 'setstate', other_target), refused='setstate',
          allow_verified=True)

    # 2. Future annotations: a crafted annotation text is not one canonical
    # expression and must never be printed as source.
    future = compile('from __future__ import annotations\ndef f(x: int) -> None:\n    return x\n', 'k48/future.py', 'exec',
                     dont_inherit=True, optimize=0)
    annotations = next(c for c in future.co_consts if type(c) is tuple and 'return' in c)
    for label, text in (('injected', 'int) -> None:\n    import os\n    def g(y'), ('keyword', 'lambda'),
                        ('attribute_keyword', 'a.None'), ('call', 'f(x)'), ('spacing', 'list[str,int]'),
                        ('quote', "'a\\'b'")):
        mutated = tuple(text if v == 'int' else v for v in annotations)
        check('future_' + label, replace_constant(future, annotations, mutated), refused='<module>',
              forbidden='import os')

    # 3. Negated first term: the second test leaves to the body instead of the
    # shared false target, so the run is not `not a and b`.
    def second_into_body(code):
        rows_ = decode(code)
        tests = [i for i, r in enumerate(rows_) if r['name'].startswith('POP_JUMP') and 'IF_TRUE' in r['name']]
        first = tests[-1]
        falses = [i for i, r in enumerate(rows_) if i > first and r['name'].startswith('POP_JUMP') and 'IF_FALSE' in r['name']]
        rows_[falses[0]]['target'] = falses[0] + 1
        return recode(code, rows_)
    check('negated_second_into_body', rebuild(seeds['negated_tests'], 'negate', second_into_body), refused='negate',
          allow_verified=True)

    # 4. Negated reducer operand: an identity test cannot be spelled negated
    # (the compiler emits `is not`, another opcode).
    def identity_leaf(code):
        rows_ = decode(code)
        first = next(i for i, r in enumerate(rows_) if r['name'].startswith('POP_JUMP'))
        # 3.13 converts the operand with TO_BOOL; an IS_OP result needs none.
        cut = first - 1 if rows_[first - 1]['name'] == 'TO_BOOL' else first
        load = rows_[cut - 1]
        assert load['name'] == 'LOAD_FAST', load
        rows_[cut:first] = [dict(name='LOAD_FAST', arg=1, target=None), dict(name='IS_OP', arg=0, target=None)]
        shift = 2 - (first - cut)
        for r in rows_:
            if r['target'] is not None and r['target'] >= first:
                r['target'] += shift
        return recode(code, rows_)
    check('negated_identity_leaf', rebuild(seeds['negated_tests'], 'divide', identity_leaf), refused='divide')

    # 5. Chain raise stub: the copied raise suffix loads another constant than
    # the failure block it stands for.
    def other_message(code):
        rows_ = decode(code)
        loads = [i for i, r in enumerate(rows_) if r['name'] == 'LOAD_CONST' and code.co_consts[r['arg']] == 'result out of range']
        consts = code.co_consts + ('other message',)
        rows_[loads[0]]['arg'] = len(consts) - 1
        return recode(code, rows_, co_consts=consts)
    check('chain_other_message', rebuild(seeds['chain_tails'], 'combine', other_message), refused='combine')

    # 6. Threaded arm: the nested false edge enters the else suite instead of
    # the join; that is another program.
    def into_else(code):
        rows_ = decode(code)
        tests = [i for i, r in enumerate(rows_) if r['name'].startswith('POP_JUMP')]
        outer, inner = tests[0], tests[1]
        rows_[inner]['target'] = rows_[outer]['target']
        return recode(code, rows_)
    check('threaded_into_else', rebuild(seeds['threaded_arms'], 'report', into_else), refused='report', allow_verified=True)

    # 7. Generator filter `not (a is b or c)`: no faithful negated clause exists.
    negated = compile('def f(s, v, w):\n    return list(x for x in s if not (x is v or w))\n', 'k48/negated.py', 'exec',
                      dont_inherit=True, optimize=0)
    check('genexpr_negated_identity', negated, refused='<genexpr>')

    # 8. Chained comparison whose cleanup copies the loop latch (3.10/3.11 layout).
    if MINOR in (10, 11):
        loop = compile('def has(option, options):\n    for i in range(len(options)):\n'
                       '        if option == options[i] != ":":\n            return options.startswith(":", i + 1)\n'
                       '    raise KeyError(option)\n', 'k48/loop_chain.py', 'exec', dont_inherit=True, optimize=0)
        check('chain_loop_latch', loop, complete=True)

        def latch_elsewhere(code):
            rows_ = decode(code)
            pops = [i for i, r in enumerate(rows_) if r['name'] == 'POP_TOP']
            jump = pops[0] + 1
            assert rows_[jump]['target'] is not None, rows_[jump]
            rows_[jump]['name'] = 'JUMP_FORWARD'
            rows_[jump]['target'] = len(rows_) - 4
            return recode(code, rows_)
        check('chain_loop_other_latch', rebuild(loop, 'has', latch_elsewhere), refused='has', allow_verified=True)

    # 9. Regression (I4 -> I5, 3.11): a module-level rotated while whose entry
    # tests mix true and false jumps. Each entry test keeps its own implicit
    # exit copy (K42's copy redirection skips rotated-loop entry tests). 3.10
    # lays the loop out differently and has never been recovered: it must
    # stay a fallback with a reason.
    rotated = compile('limit = 7\nitems = [3]\ndef rejected(value):\n    return False\n'
                      'while (2 < limit and not rejected(items[0])) and items[0]:\n    limit -= 1\n',
                      'k48/rotated_entry.py', 'exec', dont_inherit=True, optimize=0)
    if MINOR >= 11:
        check('rotated_entry', rotated, complete=True)
    else:
        check('rotated_entry', rotated, refused='<module>')

    report = dict(interpreter=oracle.fingerprint(), counts=dict(counts), rows=rows)
    (args.work/'report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(tag, json.dumps(dict(counts), sort_keys=True))


if __name__ == '__main__':
    main()

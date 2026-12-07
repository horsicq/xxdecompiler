# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K78 review witnesses. Compile and compare only; never execute specimens."""
import argparse
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as H


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--observe', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    records = []

    def check(label, root, name=None, refusal=False, required=True):
        path = args.work / (label + '.pyc')
        output = args.work / (label + '.py')
        H.write_pyc(path, root)
        unit = H.run(args.driver, path, output)
        comparison = H.verdict(root, unit, output)
        outcome = H.entry(unit, name)['outcome'] if name else ('structured' if unit['complete'] else 'fallback')
        row = dict(case=label, refusal=refusal, required=required, outcome=outcome,
                   unit=unit, comparison=comparison)
        records.append(row)
        (args.work / 'results.json').write_text(json.dumps(records, indent=2) + '\n')
        print(label, outcome, comparison['status'], flush=True)
        if not args.observe:
            assert comparison['status'] in ('verified', 'incomplete'), row
            assert unit['structured'] == sum(o['status'] == 'verified' for o in comparison['code_objects']), row
            if required:
                assert (outcome in ('fallback', 'failed')) if refusal else (outcome == 'structured'), row

    def edit(label, root, name, mutate):
        body = H.child(root, name)
        rows = H.decode(body)
        before = [r[:] for r in rows]
        mutate(rows, body)
        assert len(rows) == len(before) and sum(a != b for a, b in zip(rows, before)) == 1, label
        check(label, H.with_child(root, name, H.changed(body, co_code=H.assemble(rows))), name, True)

    def typed_source(body, handler, after=''):
        return ('def f(a, b, c):\n    while True:\n        try:\n' + body +
                '        except LookupError:\n' + handler + after)

    # 1.1 / 2.2: an implicit handler tail cannot skip the rest of the loop.
    for kind, handler in (('call', '            b()\n'), ('pass', '            pass\n')):
        root = H.module(typed_source('            a()\n', handler, '        c()\n'))
        check('tail-after-' + kind + '-control', root, 'f')
        if sys.version_info >= (3, 8):
            def backward(rows, body):
                pop = next(i for i, r in enumerate(rows) if r[0] == 'POP_EXCEPT')
                assert rows[pop + 1][0] == 'JUMP_FORWARD'
                rows[pop + 1][0] = 'JUMP_ABSOLUTE'
                rows[pop + 1][2] = 0
            edit('tail-after-' + kind + '-backward', root, 'f', backward)
        explicit = H.module(typed_source('            a()\n', handler + '            continue\n', '        c()\n'))
        check('tail-after-' + kind + '-explicit-control', explicit, 'f', required=False)

    # 1.2: changing only the first load can make a multi-op test foldable.
    for expression in ('-flag', '+flag', '~flag', 'flag + 1', '(flag, 1)', 'not flag',
                       '-flag < 1', '-flag + action(1)', 'flag and action(1)',
                       '(flag, 1)[0]', 'action(-flag)', 'flag + action(1)'):
        label = {'-flag': 'negative', '+flag': 'positive', '~flag': 'invert',
                 'flag + 1': 'binary', '(flag, 1)': 'tuple', 'not flag': 'not',
                 '-flag < 1': 'compare', '-flag + action(1)': 'partial-binary',
                 'flag and action(1)': 'partial-bool', '(flag, 1)[0]': 'subscript',
                 'action(-flag)': 'call', 'flag + action(1)': 'nonfolding'}[expression]
        root = H.module('def f(flag, action):\n    while ' + expression + ':\n        try:\n'
                        '            flag = action(1)\n        except:\n            flag = 0\n    return 17\n')
        check('fold-' + label + '-control', root, 'f')
        def constant(rows, body):
            at = next(i for i, r in enumerate(rows) if r[0] == 'LOAD_FAST' and body.co_varnames[r[1]] == 'flag')
            rows[at][0:2] = ['LOAD_CONST', next(i for i, v in enumerate(body.co_consts) if type(v) is int and v == 1)]
        if label == 'nonfolding':
            body = H.child(root, 'f')
            rows = H.decode(body)
            constant(rows, body)
            check('fold-' + label + '-literal-control', H.with_child(root, 'f',
                  H.changed(body, co_code=H.assemble(rows))), 'f')
        else:
            edit('fold-' + label + '-constant', root, 'f', constant)

    # 1.3: peephole-threaded normal exits retain their absolute spelling.
    for kind, handler in (('pass', '            pass\n'), ('call', '            b()\n')):
        root = H.module(typed_source('            a()\n', handler))
        check('thread-' + kind + '-control', root, 'f')
        for side in ('try', 'handler'):
            def forward(rows, body):
                latch = max(i for i, r in enumerate(rows) if r[0] == 'JUMP_ABSOLUTE')
                if side == 'try':
                    setup = next(i for i, r in enumerate(rows) if r[0] in ('SETUP_EXCEPT', 'SETUP_FINALLY'))
                    at = rows[setup][2] - 1
                else:
                    pop = next(i for i, r in enumerate(rows) if r[0] == 'POP_EXCEPT')
                    at = pop + 1
                assert rows[at][0] == 'JUMP_ABSOLUTE' and at < latch
                rows[at][0], rows[at][2] = 'JUMP_FORWARD', latch
            edit('thread-' + kind + '-' + side + '-forward', root, 'f', forward)

    # 1.4: pin downstream release-specific setup admission for every new shape.
    if sys.version_info < (3, 8):
        for filename, name in (('loop_headers', 'poll'), ('loop_headers', 'repeat'),
                               ('protected_else', 'exhaust'), ('bare_terminals', 'first_failure')):
            root = compile((HERE / 'k78/sources' / (filename + '.py')).read_bytes(), '<review>', 'exec', dont_inherit=True)
            check('setup-' + name + '-control', root, name)
            def setup(rows, body):
                at = next(i for i, r in enumerate(rows) if r[0] == 'SETUP_EXCEPT')
                rows[at][0] = 'SETUP_FINALLY'
            edit('setup-' + name + '-finally', root, name, setup)

    # 2.1: None-last cleanup and physical-line/peephole boundaries.
    for count in (1, 120, 128, 140, 200):
        source = 'with context as resource:\n    value = action(\n' + '        11,\n' * count + '    )\n'
        root = H.module(source)
        check('none-last-%d-control' % count, root, required=count == 1)
        check('none-last-%d-lines' % count, H.changed(root, co_lnotab=b''), required=False)
    print(json.dumps(dict(cases=len(records), refusals=sum(r['refusal'] for r in records))))


if __name__ == '__main__':
    main()

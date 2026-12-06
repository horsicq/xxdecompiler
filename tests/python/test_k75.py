# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Repeated 3.6 peephole histories: strict controls and isolated edits."""
import argparse
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    assert sys.version_info[:2] == (3, 6)
    args.work.mkdir(parents=True, exist_ok=True)
    records = []

    def check(label, root, refuse=False, complete=False):
        pyc = args.work / (label + '.pyc')
        output = args.work / (label + '.py')
        support.write_pyc(pyc, root)
        unit = support.run(args.driver, pyc, output)
        verdict = support.verdict(root, unit, output)
        row = dict(case=label, unit=unit, comparison=verdict)
        records.append(row)
        (args.work / 'results.json').write_text(json.dumps(records, indent=2) + '\n')
        assert verdict['status'] in ('verified', 'incomplete'), row
        assert sum(o['status'] == 'verified' for o in verdict['code_objects']) == unit['structured'], row
        if refuse:
            assert support.entry(unit, 'f')['outcome'] in ('fallback', 'failed'), row
        if complete:
            assert unit['complete'] and verdict['status'] == 'verified', row
        return output

    source = HERE / 'k75/sources/repeated_folds.py'
    root = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
    output = check('fixture', root, complete=True)
    expected = HERE / 'k75/expected/py36/repeated_folds.py'
    if args.update_snapshots:
        expected.parent.mkdir(parents=True, exist_ok=True)
        expected.write_bytes(output.read_bytes())
    assert expected.read_bytes() == output.read_bytes()

    root = support.module('def f(flag):\n    if flag:\n        return (None, -1)\n    return (None, -1)\n')
    body = support.child(root, 'f')
    assert body.co_consts == (None, 1, -1, (None, -1), -1, (None, -1))
    check('control', root, complete=True)
    edits = [('stack', dict(co_stacksize=body.co_stacksize + 1)),
             ('unused', dict(co_consts=body.co_consts + (71,))),
             ('operand', dict(co_consts=(None, 2) + body.co_consts[2:])),
             ('result1', dict(co_consts=body.co_consts[:2] + (-2,) + body.co_consts[3:])),
             ('result2', dict(co_consts=body.co_consts[:4] + (-2,) + body.co_consts[5:])),
             ('tuple1', dict(co_consts=body.co_consts[:3] + ((None, -2),) + body.co_consts[4:])),
             ('tuple2', dict(co_consts=body.co_consts[:5] + ((None, -2),))),
             ('flags', dict(co_flags=body.co_flags | 0x20))]
    for label, fields in edits:
        check(label, support.with_child(root, 'f', support.changed(body, **fields)), refuse=True)
    for i, row in enumerate(support.decode(body)):
        if row[0] != 'LOAD_CONST':
            continue
        rows = support.decode(body)
        rows[i][1] = 5 if row[1] == 3 else 3
        check('load-%d' % i, support.with_child(root, 'f', support.changed(body, co_code=support.assemble(rows))), refuse=True)
    # Each instruction and child/header fact is also exercised by the shared
    # R6 edit bank against this fixture; that separate bank records its own
    # comparison results in work/K75.
    print(json.dumps(dict(cases=len(records), refusals=len(records) - 2)))


if __name__ == '__main__':
    main()

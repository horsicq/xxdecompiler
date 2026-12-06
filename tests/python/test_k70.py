# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K70 original fixtures and one-fact bytecode refusals. Compile only."""
import argparse
import json
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_k40_legacy as support

HERE = Path(__file__).resolve().parent
MINOR = sys.version_info[1]

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    parser.add_argument('--baseline', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    records = []
    def check(label, root, refuse=False, complete=False):
        pyc = args.work / (label + '.pyc')
        output = args.work / (label + '.py')
        support.write_pyc(pyc, root)
        unit = support.run(args.driver, pyc, output)
        comparison = support.verdict(root, unit, output)
        row = dict(case=label, unit=unit, comparison=comparison)
        records.append(row)
        (args.work / 'results.json').write_text(json.dumps(records, indent=2) + '\n')
        assert comparison['status'] in ('verified', 'incomplete'), row
        assert sum(x['status'] == 'verified' for x in comparison['code_objects']) == unit['structured'], row
        if refuse:
            assert support.entry(unit, 'f')['outcome'] in ('fallback', 'failed'), row
        if complete:
            assert unit['complete'] and comparison['status'] == 'verified', row
        return output
    for path in sorted((HERE / 'k70/sources').glob('*.py')):
        root = compile(path.read_bytes(), str(path), 'exec', dont_inherit=True, optimize=0)
        output = check(path.stem, root, complete=not args.baseline and not (MINOR == 8 and path.stem == 'pending_returns'))
        if not args.baseline:
            expected = HERE / 'k70/expected' / ('py%d%d' % sys.version_info[:2]) / path.name
            if args.update_snapshots:
                expected.parent.mkdir(parents=True, exist_ok=True)
                expected.write_bytes(output.read_bytes())
            assert expected.read_bytes() == output.read_bytes(), (path, expected)
    root = support.module('async def f(manager, value):\n    async with manager as resource:\n        resource(value)\n    return value\n')
    body = support.child(root, 'f')
    check('single-control', root, complete=not args.baseline)
    # Each edit retains the original byte count and original line table.
    raw = support.decode(body)
    setup = next(i for i, r in enumerate(raw) if r[0] == 'SETUP_ASYNC_WITH')
    enter = setup - 4
    handler = raw[setup][2]
    mutations = []
    for i, r in enumerate(raw):
        if r[0] in ('BEFORE_ASYNC_WITH', 'GET_AWAITABLE', 'YIELD_FROM', 'WITH_CLEANUP_START',
                    'WITH_CLEANUP_FINISH', 'END_FINALLY', 'BEGIN_FINALLY', 'WITH_EXCEPT_START', 'POP_BLOCK', 'POP_EXCEPT'):
            mutations.append(('erase-%d-%s' % (i, r[0]), i, ['NOP', 0, None]))
    for label, target in [('body', setup + 1), ('after-handler', handler + 1), ('entry', enter)]:
        if target > setup:
            mutations.append(('setup-target-' + label, setup, ['SETUP_ASYNC_WITH', 0, target]))
    mutations.append(('setup-kind', setup, ['SETUP_FINALLY', 0, handler]))
    # A non-None await send value is not a compiler suspension triple.
    for i, r in enumerate(raw):
        if r[0] == 'GET_AWAITABLE' and i + 1 < len(raw):
            replacement = list(raw[i + 1]); replacement[1] = len(body.co_consts)
            rows = [list(x) for x in raw]; rows[i + 1] = replacement
            changed = support.changed(body, co_code=support.assemble(rows), co_consts=body.co_consts + (71,))
            check('await-send-%d' % i, support.with_child(root, 'f', changed), refuse=True)
    for label, at, replacement in mutations:
        rows = [list(x) for x in raw]; rows[at] = replacement
        data = support.assemble(rows)
        assert len(data) == len(body.co_code), label
        changed = support.changed(body, co_code=data)
        check(label, support.with_child(root, 'f', changed), refuse=True)
    for label, fields in [('stack-plus', dict(co_stacksize=body.co_stacksize + 1)),
                           ('stack-minus', dict(co_stacksize=body.co_stacksize - 1)),
                           ('flags', dict(co_flags=body.co_flags & ~0x80)),
                           ('unused-name', dict(co_names=body.co_names + ('unseen',))),
                           ('unused-local', dict(co_varnames=body.co_varnames + ('unseen',), co_nlocals=body.co_nlocals + 1)),
                           ('unused-constant', dict(co_consts=body.co_consts + (73,)))]:
        check(label, support.with_child(root, 'f', support.changed(body, **fields)), refuse=True)
    # A target-only edit tries to enter the acquisition and cleanup triples.
    branching = support.module('async def f(manager, value):\n    if value:\n        async with manager as resource:\n            resource(value)\n    return value\n')
    branchbody = support.child(branching, 'f')
    rows = support.decode(branchbody)
    jump = next(i for i, r in enumerate(rows) if r[0] == 'POP_JUMP_IF_FALSE')
    start = next(i for i, r in enumerate(rows) if r[0] == 'BEFORE_ASYNC_WITH')
    handler = next(r[2] for r in rows if r[0] == 'SETUP_ASYNC_WITH')
    for target in list(range(start + 1, start + 5)) + [handler, handler + 1, handler + 2]:
        edited = [list(r) for r in rows]; edited[jump][2] = target
        changed = support.changed(branchbody, co_code=support.assemble(edited))
        check('incoming-%d' % target, support.with_child(branching, 'f', changed), refuse=True)
    # Reordering only one metadata table must not be excused as compiler order.
    order = support.module('def f(target):\n    try:\n        target.body(17)\n    finally:\n        target.finish(23)\n')
    ordered = support.child(order, 'f')
    check('finally-order-control', order, complete=not args.baseline)
    for label, fields in [('names', dict(co_names=tuple(reversed(ordered.co_names)))),
                           ('constants', dict(co_consts=ordered.co_consts[:1] + tuple(reversed(ordered.co_consts[1:])))),
                           ('stack', dict(co_stacksize=ordered.co_stacksize + 1))]:
        # Raw indexes stay fixed: these can also be valid different sources.
        # The unchanged comparator, rather than a blanket refusal, decides.
        check('finally-order-' + label, support.with_child(order, 'f', support.changed(ordered, **fields)))
    terminal = support.module('async def f(manager, value):\n    async with manager:\n        return value\n')
    check('pending-return-control', terminal, refuse=MINOR == 8, complete=not args.baseline and MINOR != 8)
    none_return = support.module('async def f(manager, operation):\n    async with manager:\n        operation()\n        return None\n')
    check('pending-none-control', none_return, refuse=MINOR == 8, complete=not args.baseline and MINOR != 8)
    raised = support.module('async def f(manager, problem):\n    async with manager:\n        raise problem\n')
    check('pending-raise-control', raised)
    raisedbody = support.child(raised, 'f')
    raisedrows = support.decode(raisedbody)
    raise_at = next(i for i, row in enumerate(raisedrows) if row[0] == 'RAISE_VARARGS')
    raisedrows[raise_at][1] = 0
    check('pending-raise-operand', support.with_child(raised, 'f', support.changed(raisedbody, co_code=support.assemble(raisedrows))), refuse=True)
    if MINOR <= 7:
        raw = support.decode(raisedbody)
        at = next(i for i, row in enumerate(raw) if row[0] == 'POP_BLOCK')
        omitted = [list(row) for row in raw[:at] + raw[at + 2:]]
        for row in omitted:
            if row[2] is not None:
                row[2] = row[2] - 2 if row[2] >= at + 2 else min(row[2], at)
        # One compiler-boundary fact is removed. Targets are relocated and
        # the line table is kept valid for the shorter instruction stream.
        changed = support.changed(raisedbody, co_code=support.assemble(omitted), co_lnotab=b'')
        check('raise-omitted-normal-epilogue', support.with_child(raised, 'f', changed), refuse=True)
    terminalbody = support.child(terminal, 'f')
    for label, fields in [('stack', dict(co_stacksize=terminalbody.co_stacksize + 1)),
                           ('flags', dict(co_flags=terminalbody.co_flags & ~0x80))]:
        check('pending-return-' + label, support.with_child(terminal, 'f', support.changed(terminalbody, **fields)), refuse=True)
    # Remap the operands with a swapped table. This changes only the compiler
    # allocation-order fact, retaining the operations and values they denote.
    for field in ('co_names', 'co_consts'):
        table = getattr(ordered, field)
        mapping = list(range(len(table)))
        first = 0 if field == 'co_names' else 1
        mapping[first], mapping[first + 1] = mapping[first + 1], mapping[first]
        rearranged = list(table)
        rearranged[first], rearranged[first + 1] = rearranged[first + 1], rearranged[first]
        rows = support.decode(ordered)
        for row in rows:
            if (field == 'co_consts' and row[0] == 'LOAD_CONST') or (field == 'co_names' and row[0] in ('LOAD_ATTR', 'LOAD_METHOD')):
                row[1] = mapping[row[1]]
        fields = {field: tuple(rearranged), 'co_code': support.assemble(rows)}
        check('allocation-remap-' + field, support.with_child(order, 'f', support.changed(ordered, **fields)), refuse=True)
    if MINOR <= 8:
        for count in (8, 64, 65):
            many = support.module('async def f(manager, value):\n' +
                ''.join('    async with manager:\n        value()\n' for _ in range(count)))
            check('manager-limit-%d' % count, many, refuse=count >= 64, complete=not args.baseline and count == 8)
    if MINOR == 9:
        for count in (8, 150):
            source = 'async def f(manager):\n    values = {\n' + ''.join('        target.key%d: %d,\n' % (i, i) for i in range(count)) + '    }\n'
            source += '    async with manager:\n        use(values)\n'
            check('async-line-%d' % count, support.module(source), complete=not args.baseline and count == 8)
            if count == 150 and not args.baseline:
                assert support.entry(records[-1]['unit'], 'f')['outcome'] == 'fallback', records[-1]
    if MINOR == 8:
        for count in (8, 150):
            source = 'mapping = {\n' + ''.join('    target.key%d: %d,\n' % (i, i) for i in range(count)) + '}\n'
            source += 'try:\n    for key in mapping:\n        if choose(key):\n            use(key)\nfinally:\n    cleanup()\n'
            check('threaded-line-%d' % count, support.module(source), complete=not args.baseline and count == 8)
            if count == 150 and not args.baseline:
                root_entry = records[-1]['unit']['code_objects'][0]
                assert root_entry['outcome'] == 'fallback' and '255 line-table byte' in root_entry['reason'], records[-1]
    print(json.dumps(dict(release='py%d%d' % sys.version_info[:2], cases=len(records), structured=sum(r['unit']['structured'] for r in records))))

if __name__ == '__main__':
    main()

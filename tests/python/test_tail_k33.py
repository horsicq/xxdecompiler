# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only counterexamples for the K33 tail recoveries.

Each recovery added by K33 relies on a small proof about jump targets, operands, constant slots,
exception-table coverage or instruction runs. For every proof this file holds the compiler form
(a control that must stay structured) and hand-mutated bytecode that CPython cannot emit and that
the proof must refuse. The general invariant of test_proof_gaps.py applies to every case: no failed
object, the output compiles, every structured object is verified by the unchanged strict comparator
and every fallback has a reason. Nothing is executed or imported.
"""
import argparse
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import test_proof_gaps as gaps
from test_proof_gaps import MINOR, decode, ins, module, rebuild, recode, table_build, table_parse


def find(rows, name, nth=0):
    hits = [i for i, row in enumerate(rows) if row['name'] == name or (name.endswith('*') and row['name'].startswith(name[:-1]))]
    return hits[nth]


def insert(rows, index, row):
    """Insert an instruction; a jump to the old instruction at index keeps pointing at it."""
    for other in rows:
        if other['target'] is not None and other['target'] >= index:
            other['target'] += 1
    rows.insert(index, row)


def mutate(source, name, change, releases):
    def build():
        if MINOR not in releases:
            return None
        base = module(source)
        if change is None:
            return base
        done = []
        def apply(code):
            rows = decode(code)
            more = change(code, rows) or {}
            done.append(True)
            return recode(code, rows, **more)
        result = rebuild(base, name, apply) if name != '<module>' else apply(base)
        assert done, name
        return result
    return build


# ---------------------------------------------------------------- comprehension filters (3.10/3.11)

LATCH = 'def f(xs, k):\n    return [x for x in xs if x.a\n            and x != k]\n'
COMP = 'f.<locals>.<listcomp>'


def latch_noncompare(code, rows):
    # The threaded filter no longer tests a comparison: no line break explains the unthreaded first edge.
    at = find(rows, 'COMPARE_OP')
    rows[at]['name'], rows[at]['arg'] = 'BINARY_SUBSCR', 0


def latch_all(code, rows):
    # Every rejection edge targets the final backward jump.
    latch = max(i for i, row in enumerate(rows) if row['name'] in ('JUMP_ABSOLUTE', 'JUMP_BACKWARD'))
    at = find(rows, 'COMPARE_OP') + 1
    assert rows[at]['target'] is not None
    rows[at]['target'] = latch
    if MINOR == 11:
        rows[at]['name'] = rows[at]['name'].replace('BACKWARD', 'FORWARD')


def latch_order(code, rows):
    # Header edge first, latch edge second: not a prefix of unthreaded edges.
    latch = max(i for i, row in enumerate(rows) if row['name'] in ('JUMP_ABSOLUTE', 'JUMP_BACKWARD'))
    header = find(rows, 'FOR_ITER')
    first = next(i for i, row in enumerate(rows) if row['target'] == latch and i != latch)
    second = find(rows, 'COMPARE_OP') + 1
    rows[first]['target'], rows[second]['target'] = header, latch
    if MINOR == 11:
        rows[first]['name'] = rows[first]['name'].replace('FORWARD', 'BACKWARD')
        rows[second]['name'] = rows[second]['name'].replace('BACKWARD', 'FORWARD')


NONE_FILTER = 'def f(xs):\n    return [x for x in xs if x is not None]\n'


def none_forward(code, rows):
    # The None test neither rejects to the header nor opens an OR filter.
    at = find(rows, 'POP_JUMP_BACKWARD_IF_NONE')
    rows[at]['name'], rows[at]['target'] = 'POP_JUMP_FORWARD_IF_NONE', at + 1


OR_FILTER = 'def f(xs, k):\n    return [x for x in xs if not x.a or x.b in k]\n'


def or_escape(code, rows):
    # The accepting edge of the first term leaves the loop body.
    header = find(rows, 'FOR_ITER')
    at = next(i for i, row in enumerate(rows) if i > header and row['target'] is not None and 'POP_JUMP' in row['name'])
    rows[at]['target'] = rows[header]['target']


# ---------------------------------------------------------------- inlined comprehension (3.13)

INLINE = 'def f(xs, k):\n    return g([x for x in xs if x is not k])\n'


def inline_gap(code, rows):
    # The restore entry no longer covers IS_OP itself: only the branch after an exact bool may be uncovered.
    at = find(rows, 'IS_OP')
    table = table_parse(code.co_exceptiontable)
    hit = [row for row in table if row[1] == rows[at]['end']]
    assert hit, table
    hit[0][1] = rows[at]['offset']
    return dict(co_exceptiontable=table_build(table))


# ---------------------------------------------------------------- rotated while with a None test (3.11)

WHILE_NONE = 'def f(tb):\n    while tb is not None:\n        g(tb)\n        tb = tb.n\n'


def while_same_sense(code, rows):
    # The latch repeats the entry sense instead of complementing it.
    at = find(rows, 'POP_JUMP_BACKWARD_IF_NOT_NONE')
    rows[at]['name'] = 'POP_JUMP_BACKWARD_IF_NONE'


def while_truth_latch(code, rows):
    # A None entry test paired with a truth latch is two different conditions.
    at = find(rows, 'POP_JUMP_BACKWARD_IF_NOT_NONE')
    rows[at]['name'] = 'POP_JUMP_BACKWARD_IF_TRUE'


WHILE_NOT = 'def f(self):\n    self.one()\n    while not self.closed:\n        self.one()\n'


def while_not_same_sense(code, rows):
    # Entry and latch both leave on a true value: the bottom test is not the loop condition.
    name = 'POP_JUMP_IF_FALSE' if MINOR == 10 else 'POP_JUMP_BACKWARD_IF_FALSE'
    at = max(i for i, row in enumerate(rows) if row['name'] == name)
    rows[at]['name'] = name.replace('FALSE', 'TRUE')


def while_not_operand(code, rows):
    # The cloned bottom test reads a different attribute than the entry test.
    hits = [i for i, row in enumerate(rows) if row['name'] == 'LOAD_ATTR' and code.co_names[row['arg'] >> (1 if MINOR >= 12 else 0)] == 'closed']
    rows[hits[-1]]['arg'] = code.co_names.index('one') << (1 if MINOR >= 12 else 0)


# ---------------------------------------------------------------- while True without a pool slot (3.10/3.11)

LOOP = "def f(self):\n    self.b = 'str'\n    while True:\n        if self.g('str'):\n            break\n"


def loop_late_constant(code, rows):
    # A constant first used inside the loop: the compiler would have kept the loop literal in front of it.
    marker = find(rows, 'NOP')
    at = next(i for i, row in enumerate(rows) if i > marker and row['name'] == 'LOAD_CONST')
    rows[at]['arg'] = len(code.co_consts)
    return dict(co_consts=code.co_consts + ('late',))


# ---------------------------------------------------------------- def header layout

HEADER = 'x = 0\n@dec\ndef f(a, b=1,\n      c=2, d=3):\n    pass\n'
ANNOTATED = ('from __future__ import annotations\nx = 0\n@dec\ndef f(self, name: str, other: Other = 5\n'
             '      ) -> int:\n    pass\n')
PENDING = 'x = [g, (1, 2), 5]\n'


def header_extra(code, rows):
    # More NOPs than folded elements.
    at = find(rows, 'NOP')
    for _ in range(3):
        insert(rows, at, ins('NOP'))


def header_parity(code, rows):
    # Two annotation NOPs behind a default tuple: the first name is always absorbed, so the count is odd.
    at = find(rows, 'NOP')
    insert(rows, at, ins('NOP'))


def pending_scalar(code, rows):
    # A NOP in front of a scalar constant while a value is pending.
    at = next(i for i, row in enumerate(rows) if row['name'] == 'LOAD_CONST' and code.co_consts[row['arg']] == 5)
    insert(rows, at, ins('NOP'))


def pending_tuple(code, rows):
    # A NOP in front of a folded tuple that no def statement claims.
    at = next(i for i, row in enumerate(rows) if row['name'] == 'LOAD_CONST' and code.co_consts[row['arg']] == (1, 2))
    insert(rows, at, ins('NOP'))


LEGACY, ALL = (10, 11), (10, 11, 12, 13)
CASES = [
    ('comp_latch_plain', mutate(LATCH, COMP, None, LEGACY), dict(structured=['f', COMP])),
    ('comp_latch_noncompare', mutate(LATCH, '<listcomp>', latch_noncompare, LEGACY), dict(refused=[COMP])),
    ('comp_latch_all', mutate(LATCH, '<listcomp>', latch_all, LEGACY), dict(refused=[COMP])),
    ('comp_latch_order', mutate(LATCH, '<listcomp>', latch_order, LEGACY), dict(refused=[COMP])),
    ('comp_none_plain', mutate(NONE_FILTER, COMP, None, (11,)), dict(structured=['f', COMP])),
    ('comp_none_forward', mutate(NONE_FILTER, '<listcomp>', none_forward, (11,)), dict(refused=[COMP])),
    ('comp_or_plain', mutate(OR_FILTER, COMP, None, LEGACY), dict(structured=['f', COMP])),
    ('comp_or_escape', mutate(OR_FILTER, '<listcomp>', or_escape, LEGACY), dict(refused=[COMP])),
    ('inline_plain', mutate(INLINE, 'f', None, (13,)), dict(structured=['f'])),
    ('inline_gap', mutate(INLINE, 'f', inline_gap, (13,)), dict(refused=['f'])),
    ('while_none_plain', mutate(WHILE_NONE, 'f', None, (11,)), dict(structured=['f'])),
    ('while_none_same_sense', mutate(WHILE_NONE, 'f', while_same_sense, (11,)), dict(refused=['f'])),
    ('while_none_truth_latch', mutate(WHILE_NONE, 'f', while_truth_latch, (11,)), dict(refused=['f'])),
    ('while_not_plain', mutate(WHILE_NOT, 'f', None, LEGACY), dict(structured=['f'])),
    ('while_not_same_sense', mutate(WHILE_NOT, 'f', while_not_same_sense, LEGACY), dict(refused=['f'])),
    ('while_not_operand', mutate(WHILE_NOT, 'f', while_not_operand, LEGACY), dict(refused=['f'])),
    ('loop_literal_plain', mutate(LOOP, 'f', None, LEGACY), dict(structured=['f'])),
    ('loop_literal_late_constant', mutate(LOOP, 'f', loop_late_constant, LEGACY), dict(refused=['f'])),
    ('header_plain', mutate(HEADER, '<module>', None, ALL), dict(structured=['<module>'])),
    ('header_extra', mutate(HEADER, '<module>', header_extra, ALL), dict(refused=['<module>'])),
    ('header_annotated_plain', mutate(ANNOTATED, '<module>', None, (12, 13)), dict(structured=['<module>'])),
    ('header_parity', mutate(ANNOTATED, '<module>', header_parity, (12, 13)), dict(refused=['<module>'])),
    ('pending_plain', mutate(PENDING, '<module>', None, ALL), dict(structured=['<module>'])),
    ('pending_scalar', mutate(PENDING, '<module>', pending_scalar, ALL), dict(refused=['<module>'])),
    ('pending_tuple', mutate(PENDING, '<module>', pending_tuple, ALL), dict(refused=['<module>'])),
]


# Fixtures: original sources under tail_k33/src. Each must decompile completely and verify strictly on
# the listed releases; the printed source is pinned by a snapshot per release.
FIXTURES = {
    'comprehension_filter_lines': (10, 11, 13),
    'comprehension_or_terms': ALL,
    'def_header_annotations': ALL,
    'def_header_lines': ALL,
    'identity_filters': ALL,
    'while_none': LEGACY,
    'while_not': LEGACY,
    'while_true_literal': ALL,
}


def check_fixtures(args, rows):
    tag = 'py3%d' % MINOR
    sources = sorted((HERE / 'tail_k33/src').glob('*.py'))
    assert {path.stem for path in sources} == set(FIXTURES), 'fixture table and tail_k33/src differ'
    for path in sources:
        name = 'fixture_' + path.stem
        if MINOR not in FIXTURES[path.stem]:
            rows[name] = 'not applicable'
            continue
        code = compile(path.read_bytes(), 'tail_k33/' + path.name, 'exec', dont_inherit=True, optimize=0)
        pyc, output = args.work / (name + '.pyc'), args.work / (name + '.py')
        gaps.write_pyc(pyc, code)
        unit = gaps.run(args.driver, pyc, output)
        result = oracle.compare_paths(pyc, output, flags=code.co_flags & 0x1fe0000, unit=unit)
        problems = []
        if unit['failed'] or unit['fallback'] or not unit['complete']:
            problems.append('fixture is not complete: %s' % [(o['qualified_name'], o['reason']) for o in unit['code_objects'] if o['outcome'] != 'structured'])
        if result['status'] != 'verified' or any(o['status'] != 'verified' for o in result['code_objects']):
            problems.append('fixture is not verified: %s %s' % (result['status'], result.get('reason', '')))
        expected = HERE / 'tail_k33/expected' / tag / path.name
        if args.update_snapshots and not problems:
            expected.parent.mkdir(parents=True, exist_ok=True)
            expected.write_bytes(output.read_bytes())
        elif not expected.is_file() or expected.read_bytes() != output.read_bytes():
            problems.append('snapshot differs: %s/%s' % (tag, path.name))
        rows[name] = dict(outcomes=[[o['qualified_name'], o['outcome'], o['reason']] for o in unit['code_objects']],
                          comparison=result['status'], comparison_reason=result.get('reason', ''), problems=problems)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--observe', action='store_true', help='record outcomes without failing')
    p.add_argument('--update-snapshots', action='store_true', help='rewrite tail_k33/expected for this release')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    rows = {}
    for name, build, rules in CASES:
        gaps.check_case(args, name, build, rules, rows)
    check_fixtures(args, rows)
    (args.work / 'summary.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(), cases=rows), indent=2) + '\n',
                                            encoding='utf-8')
    bad = {name: row['problems'] for name, row in rows.items() if isinstance(row, dict) and row['problems']}
    brief = {name: (row if isinstance(row, str) else [o[1] for o in row['outcomes']]) for name, row in rows.items()}
    print(json.dumps(dict(cases=brief, problems=bad)))
    return 0 if args.observe or not bad else 1


if __name__ == '__main__':
    raise SystemExit(main())

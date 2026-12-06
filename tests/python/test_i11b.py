# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I11b: checks from the review of K76's refusals, 3.10-3.14 (compile only).

Fixture: i11b/sources/review.py. Nothing is imported or executed.

Controls that must be recovered and compare equal: among them the shapes K76's
first refusals lost (3.12 else suite ending with a loop in front of a copied
short continuation; a match case ending with an infinite loop whose break
leaves to the join behind the match).
Refusals: a compiler-made input that I11 accepted with a mismatch (an infinite
loop ending an if arm inside a for body, 3.12-3.14) and single-fact edits that
were accepted with a mismatch before I11b:
- the inner infinite loop's continue retargeted to the FOR_ITER of the
  enclosing for (3.10, 3.11): the edited jump was taken for the for latch;
- the uninterruptible handler exit of a while loop widened to the
  interruptible JUMP_BACKWARD when the handler ends with an if that only
  falls through (3.13). JUMP_BACKWARD carries a cache unit, so this edit
  relays the code (every jump, exception-table offset and line unit).
Line edits: no line-table edit of a protected if whose body returns may be
accepted with a mismatch (3.12-3.14).
"""
import argparse, opcode, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'k76'))
import test_proof_gaps as H
import edits as E

MINOR = sys.version_info[1]
SEED = HERE / 'i11b' / 'sources' / 'review.py'

VERIFIED = {
    10: ('else_loop_return', 'else_loop_call', 'arm_forever', 'while_handler_if', 'for_handler_if',
         'while_handler_if_continue', 'try_if_return'),
    11: ('else_loop_return', 'else_while_assign', 'else_loop_call', 'arm_forever', 'while_handler_if',
         'for_handler_if', 'while_handler_if_continue', 'try_if_return'),
    12: ('else_loop_return', 'else_while_assign', 'else_loop_call', 'case_forever', 'while_handler_if',
         'for_handler_if', 'while_handler_if_continue', 'try_if_return'),
    13: ('else_loop_return', 'else_while_assign', 'else_loop_call', 'case_forever', 'while_handler_if',
         'for_handler_if', 'while_handler_if_continue', 'try_if_return'),
    14: ('else_loop_return', 'else_while_assign', 'else_loop_call', 'for_handler_if', 'try_if_return'),
}
REFUSED = {12: ('arm_forever',), 13: ('arm_forever',), 14: ('arm_forever',)}


def widen(code, index):
    """rows[index], a JUMP_BACKWARD_NO_INTERRUPT, as JUMP_BACKWARD with the code relaid; None if not possible."""
    rows = H.decode(code)
    if rows[index]['name'] != 'JUMP_BACKWARD_NO_INTERRUPT' or any(r['name'] == 'EXTENDED_ARG' for r in rows):
        return None
    names = [r['name'] for r in rows]
    sizes = [r['end'] - r['offset'] for r in rows]
    names[index] = 'JUMP_BACKWARD'
    sizes[index] = 2 + 2 * H.caches(opcode.opmap['JUMP_BACKWARD'])
    starts, at = [], 0
    for size in sizes:
        starts.append(at)
        at += size
    remap = dict(zip([r['offset'] for r in rows] + [len(code.co_code)], starts + [at]))
    raw = bytearray()
    for i, r in enumerate(rows):
        arg = r['arg'] or 0
        end = starts[i] + sizes[i]
        if r['target'] is not None:
            target = starts[r['target']]
            arg = (end - target) // 2 if 'BACKWARD' in names[i] else (target - end) // 2
            if not 0 <= arg < 256:
                return None
        tail = bytes(sizes[i] - 2) if i == index else bytes(code.co_code[r['offset'] + 2:r['end']])
        raw += bytes([opcode.opmap[names[i]], arg]) + tail
    lines, units = E.unit_lines(code), []
    for i, r in enumerate(rows):
        units += [lines[r['offset'] // 2]] * (sizes[i] // 2)
    entries = H.table_parse(code.co_exceptiontable)
    for e in entries:
        e[0], e[1], e[2] = remap[e[0]], remap[e[1]], remap[e[2]]
    fresh = code.replace(co_code=bytes(raw), co_exceptiontable=H.table_build(entries))
    fresh = fresh.replace(co_linetable=E.line_table(fresh, units))
    check = H.decode(fresh)
    assert [r['name'] for r in check] == names and [r['target'] for r in check] == [r['target'] for r in rows]
    return fresh


_apply = E.apply


def apply(code, m):
    return widen(code, m[1]) if m[0] == 'widen' else _apply(code, m)


E.apply = apply


def for_iter_continue(rows, code):
    """The inner loop's continue (first backward jump not at FOR_ITER) retargeted to FOR_ITER."""
    head = next(i for i, r in enumerate(rows) if r['name'] == 'FOR_ITER')
    jump = next(i for i, r in enumerate(rows) if r['name'] in ('JUMP_ABSOLUTE', 'JUMP_BACKWARD')
                and r['target'] is not None and r['target'] != head)
    return [('jump', jump, head)]


def widened_exit(rows, code):
    return [('widen', i) for i, r in enumerate(rows)
            if r['name'] == 'JUMP_BACKWARD_NO_INTERRUPT' and i and rows[i - 1]['name'] == 'POP_EXCEPT']


def line_edits(rows, code):
    return [m for m in E.mutations(code) if m[0] in ('nolines', 'line', 'line_only', 'line_only_nops')]


# (function, edit picker, every picked edit must be refused)
EDITS = {
    10: [('for_forever', for_iter_continue, True)],
    11: [('for_forever', for_iter_continue, True)],
    12: [('try_if_return', line_edits, False)],
    13: [('while_handler_if', widened_exit, True), ('try_if_return', line_edits, False)],
    14: [('try_if_return', line_edits, False)],
}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    a = p.parse_args()
    if MINOR not in VERIFIED:
        print('I11b: no cases for 3.%d' % MINOR)
        return 0
    work = a.work / ('py3%d' % MINOR)
    work.mkdir(parents=True, exist_ok=True)
    driver = a.driver.resolve()
    texts = dict(E.functions(SEED))
    failures, checked = [], 0
    for name in VERIFIED[MINOR] + REFUSED.get(MINOR, ()):
        rows, _ = E.run_batch(driver, work, 'i11b_%s' % name, name, texts[name], [('none',)], False)
        checked += 1
        want = 'verified' if name in VERIFIED[MINOR] else None
        status = rows[0]['status'] if rows else 'missing'
        if (want and status != want) or (not want and status not in ('fallback', 'failed')):
            failures.append((name, 'unedited', status, rows[0]['reason'] if rows else None))
    for name, pick, refuse in EDITS.get(MINOR, ()):
        base = [c for c in E.tree(H.module(texts[name])) if c.co_name == name][0]
        muts = [m for m in pick(H.decode(base), base) if E.apply(base, m) is not None]
        if not muts:
            failures.append((name, 'no applicable edit'))
            continue
        for at in range(0, len(muts), 150):
            part = muts[at:at + 150]
            rows, _ = E.run_batch(driver, work, 'i11b_%s_%d' % (name, at), name, texts[name], part, False)
            got = {r['i']: r for r in rows}
            for i, m in enumerate(part):
                checked += 1
                r = got.get(i)
                if r is None:
                    failures.append((name, m, 'edit not applied'))
                elif r['status'] == 'MISMATCH' or r['status'] == 'driver_failed' or (refuse and r['status'] not in ('fallback', 'failed')):
                    failures.append((name, m, r['status'], r['reason']))
    for f in failures:
        print('FAIL', f)
    print('I11b 3.%d: %d cases, %d failures' % (MINOR, checked, len(failures)))
    return 1 if failures else 0


if __name__ == '__main__':
    raise SystemExit(main())

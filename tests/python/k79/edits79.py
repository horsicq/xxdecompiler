# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K79 single-fact edits: K76's generator (k76/edits.py) plus raw spellings it does not change.

    <py3x> -I -B edits79.py --driver D --work W --seeds S... [--only NAME...] [--chunk N]

Added edits, for every instruction of the function:
  respell   JUMP_BACKWARD <-> JUMP_BACKWARD_NO_INTERRUPT in place (3.11, 3.12: same size).
            3.13 gives JUMP_BACKWARD a cache entry. 'resized' is the single-fact edit there: the
            instruction is replaced, the code is assembled again and the exception table and the
            line table follow the moved offsets ('relayout' is its control: the same rebuild with
            no opcode changed). 'nop_first' and 'nop_last' keep the size with one NOP in front of
            or behind the jump; they are two-fact inputs.
  argbit    one low operand bit of LOAD_GLOBAL (null), LOAD_ATTR (method), LOAD_SUPER_ATTR
            (method, two-argument form) and COMPARE_OP (mask and boolean-conversion bits).
A batch whose copies report the whole-input work limit is split until no copy reports it, so no
edit is counted as refused without being judged. Nothing is imported or executed.
"""
import ctypes as _ctypes, sys as _sys  # I13: crashes end with their code, never a Windows dialog
if _sys.platform == 'win32': _ctypes.windll.kernel32.SetErrorMode(_ctypes.windll.kernel32.SetErrorMode(0) | 0x0001 | 0x0002 | 0x8000)
import argparse, json, opcode, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE.parent / 'k76'))
import test_proof_gaps as H
import edits as E

MINOR = sys.version_info[1]
TAG = E.TAG
BITS = {'LOAD_GLOBAL': (1,), 'LOAD_ATTR': (1,) if MINOR >= 12 else (), 'LOAD_SUPER_ATTR': (1, 2),
        'COMPARE_OP': (1, 2, 4, 8, 16) if MINOR >= 13 else (1, 2, 4, 8) if MINOR == 12 else ()}
K76_APPLY = E.apply
K76_MUTATIONS = E.mutations


def extra(code):
    out = []
    if MINOR < 11:
        return out
    for i, row in enumerate(H.decode(code)):
        name = row['name']
        if name in ('JUMP_BACKWARD', 'JUMP_BACKWARD_NO_INTERRUPT') and not E.has_prefix(code, row):
            other = 'JUMP_BACKWARD_NO_INTERRUPT' if name == 'JUMP_BACKWARD' else 'JUMP_BACKWARD'
            if H.caches(opcode.opmap[name]) == H.caches(opcode.opmap[other]):
                out.append(('respell', i, other))
            else:
                out.append(('respell', i, 'resized'))
                if name == 'JUMP_BACKWARD':
                    out.extend([('respell', i, 'nop_first'), ('respell', i, 'nop_last')])
        for bit in BITS.get(name, ()):
            if not E.has_prefix(code, row):
                out.append(('argbit', i, bit))
    if MINOR >= 13 and any(m[0] == 'respell' for m in out):
        out.append(('relayout',))
    return out


def rebuilt(code, rows, fresh):
    """The code object with instructions `fresh` (same count as rows) assembled again; the exception
    table and a line table (lines only) follow the moved offsets."""
    raw = H.assemble(fresh)
    moved = H.decode(code.replace(co_code=raw))
    if len(moved) != len(rows):
        return None
    where = {old['offset']: new['offset'] for old, new in zip(rows, moved)}
    where[len(code.co_code)] = len(raw)
    entries = H.table_parse(code.co_exceptiontable)
    if any(e[k] not in where for e in entries for k in (0, 1, 2)):
        return None
    entries = [[where[e[0]], where[e[1]], where[e[2]], e[3], e[4]] for e in entries]
    old_lines = E.unit_lines(code)
    lines = [None] * (len(raw) // 2)
    for old, new, end in zip(rows, moved, [r['offset'] for r in moved[1:]] + [len(raw)]):
        for unit in range(new['offset'] // 2, end // 2):
            lines[unit] = old_lines[old['offset'] // 2]
    changed = code.replace(co_code=raw, co_exceptiontable=H.table_build(entries))
    return changed.replace(co_linetable=E.line_table(changed, lines))


def mutations(code):
    return K76_MUTATIONS(code) + extra(code)


def apply(code, m):
    if m[0] not in ('respell', 'argbit', 'relayout'):
        return K76_APPLY(code, m)
    if m[0] == 'relayout' or m[2] == 'resized':
        rows = H.decode(code)
        if any(E.has_prefix(code, r) for r in rows):
            return None
        fresh = [dict(r) for r in rows]
        if m[0] == 'respell':
            name = fresh[m[1]]['name']
            fresh[m[1]]['name'] = 'JUMP_BACKWARD_NO_INTERRUPT' if name == 'JUMP_BACKWARD' else 'JUMP_BACKWARD'
        return rebuilt(code, rows, fresh)
    row = H.decode(code)[m[1]]
    raw = bytearray(code.co_code)
    at = E.op_at(row)
    assert raw[at] == opcode.opmap[row['name']]
    if m[0] == 'argbit':
        raw[at + 1] ^= m[2]
    elif m[2] == 'nop_first':
        raw[at], raw[at + 1] = opcode.opmap['NOP'], 0
        raw[at + 2], raw[at + 3] = opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT'], code.co_code[at + 1]
    elif m[2] == 'nop_last':
        if code.co_code[at + 1] < 1:
            return None
        raw[at], raw[at + 1] = opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT'], code.co_code[at + 1] - 1
        raw[at + 2], raw[at + 3] = opcode.opmap['NOP'], 0
    else:
        raw[at] = opcode.opmap[m[2]]
    return code.replace(co_code=bytes(raw))


def install():
    """Make k76/edits.py (run_batch and callers) use the extended set."""
    E.apply = apply
    E.mutations = mutations


def sweep(driver, work, stem, name, text, muts, nested=False, chunk=150):
    """E.run_batch over muts in batches, splitting a batch while a copy reports the work limit."""
    install()

    def run(part, index, label):
        # part[0] is the unedited control copy; index[k] is part[k]'s position in muts (I13).
        rows, status = E.run_batch(driver, work, '%s_%s' % (stem, label), name, text, part, nested)
        edits = part[1:]
        if len(edits) > 1 and any('work limit' in str(r.get('reason')) for r in rows):
            half = len(edits) // 2
            first = run(part[:1] + edits[:half], index[:1] + index[1:1 + half], label + 'a')
            second = run(part[:1] + edits[half:], index[:1] + index[1 + half:], label + 'b')
            return first + [r for r in second if r['m'] != ['none']]
        for r in rows:
            r['module_status'] = status
            r['edit'] = index[r['i']]
        return rows
    rows = []
    assert muts and muts[0] == ('none',)
    for at in range(0, len(muts), chunk):
        part = muts[at:at + chunk]
        index = list(range(at, at + len(part)))
        if at:
            part = [('none',)] + part
            index = [0] + index
        got = run(part, index, str(at))
        rows.extend(r for r in got if not (at and r['m'] == ['none']))
    return rows


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--seeds', type=Path, nargs='+', required=True)
    p.add_argument('--only', nargs='*')
    p.add_argument('--extra-only', action='store_true', help='only the edits this file adds')
    p.add_argument('--chunk', type=int, default=150)
    a = p.parse_args()
    install()
    work = a.work / TAG
    work.mkdir(parents=True, exist_ok=True)
    results, t0 = [], time.time()
    for seed in a.seeds:
        for name, text in E.functions(seed):
            if a.only and name not in a.only:
                continue
            base = [c for c in E.tree(H.module(text)) if c.co_name == name][0]
            muts = [('none',)] + (extra(base) if a.extra_only else mutations(base))
            counts = {}
            for r in sweep(a.driver, work, '%s_%s' % (seed.stem, name), name, text, muts, chunk=a.chunk):
                r.update(seed=seed.stem, function=name, release=TAG)
                counts[r['status']] = counts.get(r['status'], 0) + 1
                if r['status'] in ('MISMATCH', 'failed', 'driver_failed'):
                    print('!!', r, flush=True)
                results.append(r)
            print(TAG, seed.stem, name, len(muts), counts, '%.0fs' % (time.time() - t0), flush=True)
    (work / 'summary.json').write_text(json.dumps(results, indent=1) + chr(10))
    totals = {}
    for r in results:
        totals[r['status']] = totals.get(r['status'], 0) + 1
    print(TAG, 'edits', len(results), totals, flush=True)
    return 1 if any(r['status'] in ('MISMATCH', 'failed', 'driver_failed') for r in results) else 0


if __name__ == '__main__':
    raise SystemExit(main())

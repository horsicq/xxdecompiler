# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K76 single-fact edits of fixture functions for releases 3.10-3.14 (compile only).

Shared by test_k76.py and usable as a sweep:
    <py3x> -I -B edits.py --driver D --work W --seeds S... [--only NAME...] [--step N]

This is the R3 review generator kept with the K76 tests. Every function of
the seed files is copied N times into one module and copy i gets edit i:
one jump retargeted to another instruction, one jump sense flipped, one
constant operand changed, the line table removed, one line fact of a NOP
changed (3.11 and later), or one exception-table
fact changed (lasti, depth, deletion, start, end, target, or one instruction
given another existing handler). The module is decompiled by the native
source driver; every structured copy is compared with the strict comparator
against the matching function of the recompiled output. A structured copy
that does not compare equal is an accepted mismatch. Nothing is imported or
executed.
"""
import ctypes as _ctypes, sys as _sys  # I13: crashes end with their code, never a Windows dialog
if _sys.platform == 'win32': _ctypes.windll.kernel32.SetErrorMode(_ctypes.windll.kernel32.SetErrorMode(0) | 0x0001 | 0x0002 | 0x8000)
import argparse, ast, dis, importlib.util, json, marshal, opcode, subprocess, sys, time, types
from pathlib import Path

TESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TESTS))
import compare_code as oracle
from sweep_batches import compare_copy, run_isolated
import test_proof_gaps as H

MINOR = sys.version_info[1]
TAG = 'py%d%d' % sys.version_info[:2]
JUMPS = H.JUMPS
SENSE = {}
for a, b in (('POP_JUMP_IF_FALSE', 'POP_JUMP_IF_TRUE'), ('POP_JUMP_IF_NONE', 'POP_JUMP_IF_NOT_NONE'),
             ('POP_JUMP_FORWARD_IF_FALSE', 'POP_JUMP_FORWARD_IF_TRUE'), ('POP_JUMP_BACKWARD_IF_FALSE', 'POP_JUMP_BACKWARD_IF_TRUE'),
             ('POP_JUMP_FORWARD_IF_NONE', 'POP_JUMP_FORWARD_IF_NOT_NONE'), ('POP_JUMP_BACKWARD_IF_NONE', 'POP_JUMP_BACKWARD_IF_NOT_NONE'),
             ('JUMP_IF_FALSE_OR_POP', 'JUMP_IF_TRUE_OR_POP')):
    if a in opcode.opmap and b in opcode.opmap:
        SENSE[a], SENSE[b] = b, a


def op_at(row):
    return row['end'] - 2 - 2 * H.caches(opcode.opmap[row['name']])


def has_prefix(code, row):
    return op_at(row) != row['offset']


def encode_jump(code, rows, index, target_index):
    """Raw bytes with rows[index] pointing at rows[target_index], or None when the size would change."""
    row = rows[index]
    name = row['name']
    if has_prefix(code, row):
        return None
    target = rows[target_index]['offset']
    op = opcode.opmap[name]
    if op in dis.hasjabs and MINOR == 10:
        arg = target // 2
        new = name
    else:
        forward = target >= row['end']
        if 'BACKWARD' in name and forward:
            new = name.replace('BACKWARD', 'FORWARD')
            if new == 'JUMP_FORWARD_NO_INTERRUPT':
                return None
        elif 'FORWARD' in name and not forward and name != 'JUMP_FORWARD':
            new = name.replace('FORWARD', 'BACKWARD')
        elif name == 'JUMP_FORWARD' and not forward:
            new = 'JUMP_BACKWARD'
        elif 'BACKWARD' not in name and not forward:
            return None
        else:
            new = name
        if new not in opcode.opmap or H.caches(opcode.opmap[new]) != H.caches(op):
            return None
        arg = (target - row['end']) // 2 if forward else (row['end'] - target) // 2
    if not 0 <= arg < 256:
        return None
    raw = bytearray(code.co_code)
    raw[op_at(row)] = opcode.opmap[new]
    raw[op_at(row) + 1] = arg
    return bytes(raw)


def unit_lines(code):
    lines = [None] * (len(code.co_code) // 2)
    for start, end, line in code.co_lines():
        for unit in range(start // 2, end // 2):
            lines[unit] = line
    return lines


def line_table(code, lines):
    """A 3.11+ location table giving code unit i the line lines[i] (None: no location)."""
    out, previous, at = bytearray(), code.co_firstlineno, 0
    units = len(code.co_code) // 2
    while at < units:
        end = at
        while end < units and end - at < 8 and lines[end] == lines[at]:
            end += 1
        if lines[at] is None:
            out.append(0x80 | (15 << 3) | (end - at - 1))
        else:
            out.append(0x80 | (13 << 3) | (end - at - 1))
            delta = lines[at] - previous
            value = (-delta << 1) | 1 if delta < 0 else delta << 1
            while value >= 64:
                out.append(64 | (value & 63))
                value >>= 6
            out.append(value)
            previous = lines[at]
        at = end
    return bytes(out)


def mutations(code):
    rows = H.decode(code)
    out = [('nolines',)]
    if MINOR >= 11:
        # Single-line facts: every NOP alone on a late line, on the first body line, without a line,
        # and as the only instruction that keeps its line.
        out.append(('line_only_nops',))
        for i, row in enumerate(rows):
            if row['name'] == 'NOP':
                out.extend([('line', i, 'late'), ('line', i, 'first'), ('line', i, 'none'), ('line_only', i)])
    for i, row in enumerate(rows):
        op = opcode.opmap[row['name']]
        if op in JUMPS and row['target'] is not None:
            for t in range(len(rows)):
                if t != row['target'] and t != i:
                    out.append(('jump', i, t))
        if row['name'] in SENSE:
            out.append(('sense', i))
        if row['name'] in ('LOAD_CONST', 'RETURN_CONST'):
            for k in range(len(code.co_consts)):
                if k != row['arg'] and type(code.co_consts[k]) is not types.CodeType:
                    out.append(('const', i, k))
    if MINOR >= 11:
        entries = H.table_parse(code.co_exceptiontable)
        starts = [r['offset'] for r in rows]
        triples = sorted({(e[2], e[3], e[4]) for e in entries})
        handlers = sorted({e[2] for e in entries} | {r['offset'] for r in rows if r['name'] == 'PUSH_EXC_INFO'})
        for k, e in enumerate(entries):
            out.append(('exc_lasti', k))
            out.append(('exc_depth', k, 1))
            if e[3]:
                out.append(('exc_depth', k, -1))
            out.append(('exc_del', k))
            for d in (-1, 1):
                out.append(('exc_start', k, d))
                out.append(('exc_end', k, d))
            for h in handlers:
                if h != e[2]:
                    out.append(('exc_target', k, h))
        for i in range(len(rows)):
            for tr in triples:
                out.append(('exc_point', i, tr))
    return out


def apply(code, m):
    rows = H.decode(code)
    kind = m[0]
    if kind == 'none':
        return code
    if kind == 'nolines':
        return code.replace(co_linetable=H.no_lines(len(code.co_code)))
    if kind in ('line', 'line_only', 'line_only_nops'):
        lines = unit_lines(code)
        known = [line for line in lines if line is not None]
        if not known:
            return None
        if kind == 'line_only_nops':
            keep = {r['offset'] // 2 for r in rows if r['name'] == 'NOP'}
            lines = [line if unit in keep else None for unit, line in enumerate(lines)]
        elif kind == 'line_only':
            unit = rows[m[1]]['offset'] // 2
            lines = [line if at == unit else None for at, line in enumerate(lines)]
        else:
            unit = rows[m[1]]['offset'] // 2
            lines[unit] = max(known) + 1 if m[2] == 'late' else min(known) if m[2] == 'first' else None
        return code.replace(co_linetable=line_table(code, lines))
    if kind == 'jump':
        raw = encode_jump(code, rows, m[1], m[2])
        return None if raw is None else code.replace(co_code=raw)
    if kind == 'sense':
        row = rows[m[1]]
        raw = bytearray(code.co_code)
        raw[op_at(row)] = opcode.opmap[SENSE[row['name']]]
        return code.replace(co_code=bytes(raw))
    if kind == 'const':
        row = rows[m[1]]
        if has_prefix(code, row) or m[2] > 255:
            return None
        raw = bytearray(code.co_code)
        raw[op_at(row) + 1] = m[2]
        return code.replace(co_code=bytes(raw))
    entries = H.table_parse(code.co_exceptiontable)
    starts = [r['offset'] for r in rows] + [len(code.co_code)]
    if kind == 'exc_lasti':
        entries[m[1]][4] ^= 1
    elif kind == 'exc_depth':
        entries[m[1]][3] += m[2]
    elif kind == 'exc_del':
        del entries[m[1]]
    elif kind in ('exc_start', 'exc_end'):
        e = entries[m[1]]
        slot = 0 if kind == 'exc_start' else 1
        if e[slot] not in starts:
            return None
        at = starts.index(e[slot]) + m[2]
        if not 0 <= at < len(starts):
            return None
        e[slot] = starts[at]
        if e[0] >= e[1]:
            return None
        for j, f in enumerate(entries):
            if j != m[1] and f[0] < e[1] and e[0] < f[1]:
                if slot == 0:
                    f[1] = e[0]
                else:
                    f[0] = e[1]
                if f[0] >= f[1]:
                    return None
    elif kind == 'exc_target':
        entries[m[1]][2] = m[2]
    elif kind == 'exc_point':
        a, b = starts[m[1]], starts[m[1] + 1]
        fresh = []
        for e in entries:
            if e[1] <= a or e[0] >= b:
                fresh.append(e)
                continue
            if tuple(e[2:]) == m[2]:
                return None
            if e[0] < a:
                fresh.append([e[0], a] + e[2:])
            if b < e[1]:
                fresh.append([b, e[1]] + e[2:])
        fresh.append([a, b] + list(m[2]))
        entries = sorted(fresh)
    else:
        raise AssertionError(m)
    return code.replace(co_exceptiontable=H.table_build(entries))


def functions(path):
    text = path.read_text(encoding='utf-8')
    lines = text.splitlines(keepends=True)
    for node in ast.parse(text).body:
        if isinstance(node, ast.FunctionDef):
            yield node.name, ''.join(lines[node.lineno - 1:node.end_lineno])


def tree(code):
    yield code
    for c in code.co_consts:
        if type(c) is types.CodeType:
            yield from tree(c)


def run_batch(driver, work, stem, name, text, muts, nested, timeout=600):
    """Copies of one function, copy i mutated by muts[i]; returns per-copy rows."""
    pieces = []
    for i in range(len(muts)):
        body = text.replace('def %s(' % name, 'def %s__m%d(' % (name, i), 1)
        if nested:
            body = 'def outer__m%d():\n' % i + ''.join('    ' + l for l in body.splitlines(keepends=True)) + '    return %s__m%d\n' % (name, i)
        pieces.append(body + '\n\n')
    module = H.module(''.join(pieces), stem + '.py')
    reference = None
    applied = {}
    def change(c):
        nonlocal reference
        i = int(c.co_name.rsplit('__m', 1)[1])
        if reference is None:
            reference = c
        assert c.co_code == reference.co_code, 'copies differ'
        fresh = apply(c, muts[i])
        applied[i] = fresh is not None
        return fresh if fresh is not None else c
    def walk(c):
        consts = tuple(walk(k) if type(k) is types.CodeType else k for k in c.co_consts)
        c = c.replace(co_consts=consts)
        return change(c) if '__m' in c.co_name and not c.co_name.startswith('outer__m') else c
    original_module = module
    module = walk(module)
    pyc, out = work / (stem + '.pyc'), work / (stem + '.py')
    if MINOR >= 14:
        # CodeType.replace drops 3.14 parameter bits; keep the compiler's bytes (K68 helper).
        from test_k68 import preserved_payload
        pyc.write_bytes(preserved_payload(module, original_module))
    else:
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(module))
    if out.exists():
        out.unlink()
    proc = subprocess.run([str(driver), str(pyc), str(out)], capture_output=True, timeout=timeout,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    rows = []
    if proc.returncode not in (0, 2):
        return [dict(i=i, m=list(muts[i]), status='driver_failed', rc=proc.returncode) for i in range(len(muts))], 'driver rc %d' % proc.returncode
    unit = json.loads(proc.stdout)
    labels = [c for c in tree(module)]
    assert len(labels) == len(unit['code_objects']), (len(labels), len(unit['code_objects']))
    outcome = {}
    for at, (c, o) in enumerate(zip(labels, unit['code_objects'])):
        if '__m' in c.co_name and not c.co_name.startswith('outer__m'):
            outcome[c.co_name] = (o['outcome'], o['reason'], c, at)
    module_status = oracle.compare_paths(pyc, out, unit=unit)['status']
    try:
        candidate = compile(out.read_bytes(), '<k76>', 'exec', dont_inherit=True, optimize=0)
        cands = {c.co_name: c for c in tree(candidate)}
    except SyntaxError as exc:
        cands = None
        module_status = 'does_not_compile'
    for i in range(len(muts)):
        if not applied.get(i):
            continue
        key = '%s__m%d' % (name, i)
        res, reason, orig, at = outcome[key]
        status = res
        detail = {}
        if res == 'structured':
            cand = cands.get(key) if cands else None
            native = unit['code_objects'][at:at + sum(1 for _ in tree(orig))]
            cmp = compare_copy(orig, cand, native) if cand is not None else dict(status='missing', reason='missing')
            status = 'verified' if cmp['status'] == 'verified' else 'MISMATCH'
            if status == 'MISMATCH':
                reason = 'CMP: ' + str(cmp.get('reason'))
            if cmp.get('recursive_mismatch'):
                detail['opaque_child_difference'] = cmp['recursive_mismatch']
        elif res == 'failed':
            status = 'failed'
        rows.append(dict(i=i, m=list(muts[i]), status=status, reason=reason, **detail))
    return rows, module_status


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--seeds', type=Path, nargs='+', required=True)
    p.add_argument('--only', nargs='*')
    p.add_argument('--nested', action='store_true')
    p.add_argument('--chunk', type=int, default=150)
    p.add_argument('--step', type=int, default=1, help='keep every Nth edit (deterministic thinning)')
    a = p.parse_args()
    work = a.work / TAG
    work.mkdir(parents=True, exist_ok=True)
    results = []
    t0 = time.time()
    for seed in a.seeds:
        for name, text in functions(seed):
            if a.only and name not in a.only:
                continue
            base = [c for c in tree(H.module(text)) if c.co_name == name][0]
            muts = [('none',)] + mutations(base)[::a.step]
            counts = {}
            for at in range(0, len(muts), a.chunk):
                part = muts[at:at + a.chunk]
                stem = '%s_%s_%d%s' % (seed.stem, name, at, '_n' if a.nested else '')
                run = lambda stem, name, text, part: run_batch(a.driver, work, stem, name, text, part, a.nested)
                for rows, mstatus in run_isolated(run, stem, name, text, part):
                    for r in rows:
                        r.update(seed=seed.stem, function=name, release=TAG, module_status=mstatus)
                        r['edit'] = at + r.get('i', 0)  # I13: index into muts, stable through batch splitting
                        counts[r['status']] = counts.get(r['status'], 0) + 1
                        if r['status'] in ('MISMATCH', 'failed', 'driver_failed', 'driver_timeout'):
                            print('!!', r, flush=True)
                    results.extend(rows)
            print(TAG, seed.stem, name, len(muts), counts, '%.0fs' % (time.time() - t0), flush=True)
    (work / ('summary%s.json' % ('_nested' if a.nested else ''))).write_text(json.dumps(results, indent=1) + chr(10))
    totals = {}
    for r in results:
        totals[r['status']] = totals.get(r['status'], 0) + 1
        if r['status'] == 'verified' and r.get('opaque_child_difference'):
            # I13: parent-only credit (an opaque child differs); kept visible beside 'verified'.
            totals['verified_parent'] = totals.get('verified_parent', 0) + 1
    print(TAG, 'edits', len(results), totals, flush=True)
    return 1 if any(r['status'] in ('MISMATCH', 'failed', 'driver_failed', 'driver_timeout') for r in results) else 0


if __name__ == '__main__':
    raise SystemExit(main())

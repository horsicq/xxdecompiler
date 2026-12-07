# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K66 single-fact block-stack edits for releases 3.6-3.10 (compile only).

Shared by test_k66.py and usable as a sweep: <py3x> -I -B blockedit.py --driver D --work W --seeds S...

R3's generator (fuzz.py) extended to code without exception tables: every
function of the seed files is copied N times into one module and copy i gets
mutation i. Besides R3's jump/sense/constant/line-table facts, it edits the
block stack itself:
  - nop:    a block instruction (SETUP_*, POP_BLOCK, POP_EXCEPT, END_FINALLY,
            BEGIN_FINALLY, POP_FINALLY, CALL_FINALLY, WITH_CLEANUP_*,
            WITH_EXCEPT_START, BREAK_LOOP, RERAISE) erased to NOP;
  - swap:   a block instruction exchanged with its neighbour (protected range
            start or end moved by one instruction, relative SETUP targets kept);
  - kind:   a SETUP_* changed into another SETUP_* of the release;
  - spell:  an argument-less block instruction changed into another one;
  - jump:   includes every SETUP_* target moved to every other instruction.
Every structured copy is compared with the strict comparator against the
recompiled source, and the block-stack coverage of both (handler of every
instruction from a static block-stack walk) is recorded as blocks_equal.
Nothing is imported or executed.
"""
import ctypes as _ctypes, sys as _sys  # I13: crashes end with their code, never a Windows dialog
if _sys.platform == 'win32': _ctypes.windll.kernel32.SetErrorMode(_ctypes.windll.kernel32.SetErrorMode(0) | 0x0001 | 0x0002 | 0x8000)
import argparse, ast, dis, importlib.util, json, marshal, opcode, subprocess, sys, time, types
from pathlib import Path

TESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TESTS))
import compare_code as oracle
from sweep_batches import compare_copy, run_isolated

MINOR = sys.version_info[1]
TAG = 'py%d%d' % sys.version_info[:2]
assert sys.version_info[0] == 3 and 6 <= MINOR <= 10, 'block-stack releases only'
UNIT = 2 if MINOR >= 10 else 1
JUMPS = set(dis.hasjrel) | set(dis.hasjabs)
SENSE = {}
for a, b in (('POP_JUMP_IF_FALSE', 'POP_JUMP_IF_TRUE'), ('JUMP_IF_FALSE_OR_POP', 'JUMP_IF_TRUE_OR_POP')):
    SENSE[a], SENSE[b] = b, a
SETUPS = [n for n in ('SETUP_LOOP', 'SETUP_EXCEPT', 'SETUP_FINALLY', 'SETUP_WITH', 'SETUP_ASYNC_WITH') if n in opcode.opmap]
PLAIN = [n for n in ('POP_BLOCK', 'POP_EXCEPT', 'END_FINALLY', 'BEGIN_FINALLY', 'WITH_CLEANUP_START', 'WITH_CLEANUP_FINISH',
                     'WITH_EXCEPT_START', 'BREAK_LOOP', 'POP_TOP') if n in opcode.opmap]
BLOCK = set(SETUPS) | set(PLAIN[:-1]) | {n for n in ('POP_FINALLY', 'CALL_FINALLY', 'RERAISE') if n in opcode.opmap}
BLOCK.discard('POP_TOP')
STOPS = {'RETURN_VALUE', 'RAISE_VARARGS', 'RERAISE', 'BREAK_LOOP', 'CONTINUE_LOOP', 'JUMP_FORWARD', 'JUMP_ABSOLUTE'}


def decode(code):
    raw, rows, at, extended, start = code.co_code, [], 0, 0, 0
    while at < len(raw):
        op, arg = raw[at], raw[at + 1] | extended
        if op == opcode.EXTENDED_ARG:
            extended = arg << 8
            at += 2
            continue
        rows.append(dict(name=opcode.opname[op], arg=arg, offset=start, end=at + 2, op_at=at, target=None))
        at += 2
        extended, start = 0, at
    starts = {row['offset']: index for index, row in enumerate(rows)}
    for row in rows:
        op = opcode.opmap[row['name']]
        if op in dis.hasjabs:
            row['target'] = starts.get(row['arg'] * UNIT)
        elif op in dis.hasjrel:
            row['target'] = starts.get(row['end'] + row['arg'] * UNIT)
    return rows


def replace(code, **kw):
    if hasattr(code, 'replace'):
        return code.replace(**kw)
    fields = ['co_argcount', 'co_kwonlyargcount', 'co_nlocals', 'co_stacksize', 'co_flags', 'co_code', 'co_consts',
              'co_names', 'co_varnames', 'co_filename', 'co_name', 'co_firstlineno', 'co_lnotab', 'co_freevars', 'co_cellvars']
    return types.CodeType(*[kw.get(f, getattr(code, f)) for f in fields])


def no_lines(code):
    if MINOR == 10:
        out, left = bytearray(), len(code.co_code)
        while left:
            step = min(left, 254)
            out += bytes((step, 0x80))
            left -= step
        return dict(co_linetable=bytes(out))
    return dict(co_lnotab=b'')


def prefixed(row):
    return row['op_at'] != row['offset']


def jump_arg(rows, row, target_index):
    """The argument that points row at rows[target_index], or None."""
    target = rows[target_index]['offset']
    op = opcode.opmap[row['name']]
    if op in dis.hasjabs:
        arg = target // UNIT
    elif target >= row['end']:
        arg = (target - row['end']) // UNIT
    else:
        return None
    return arg if 0 <= arg < 256 else None


def put(raw, row, name, arg):
    raw[row['op_at']] = opcode.opmap[name]
    raw[row['op_at'] + 1] = arg


def mutations(code):
    rows = decode(code)
    out = [('nolines',)]
    for i, row in enumerate(rows):
        op = opcode.opmap[row['name']]
        if op in JUMPS and row['target'] is not None:
            for t in range(len(rows)):
                if t != row['target'] and t != i:
                    out.append(('jump', i, t))
        if row['name'] in SENSE:
            out.append(('sense', i))
        if row['name'] == 'LOAD_CONST':
            for k in range(len(code.co_consts)):
                if k != row['arg'] and type(code.co_consts[k]) is not types.CodeType:
                    out.append(('const', i, k))
        if row['name'] in BLOCK:
            out.append(('nop', i))
            if i + 1 < len(rows):
                out.append(('swap', i))
            if i:
                out.append(('swap', i - 1))
        if row['name'] in SETUPS:
            for other in SETUPS:
                if other != row['name']:
                    out.append(('kind', i, other))
        if row['name'] in PLAIN and row['name'] != 'POP_TOP' or row['name'] == 'POP_TOP' and i and rows[i - 1]['name'] in BLOCK:
            for other in PLAIN:
                if other != row['name']:
                    out.append(('spell', i, other))
    seen, unique = set(), []
    for m in out:
        if m not in seen:
            seen.add(m)
            unique.append(m)
    return unique


def apply(code, m):
    rows = decode(code)
    kind = m[0]
    if kind == 'none':
        return code
    if kind == 'nolines':
        return replace(code, **no_lines(code))
    raw = bytearray(code.co_code)
    if kind == 'jump':
        row = rows[m[1]]
        arg = jump_arg(rows, row, m[2])
        if prefixed(row) or arg is None:
            return None
        put(raw, row, row['name'], arg)
    elif kind == 'sense':
        row = rows[m[1]]
        put(raw, row, SENSE[row['name']], raw[row['op_at'] + 1])
    elif kind == 'const':
        row = rows[m[1]]
        if prefixed(row) or m[2] > 255:
            return None
        put(raw, row, row['name'], m[2])
    elif kind == 'nop':
        row = rows[m[1]]
        if prefixed(row):
            return None
        put(raw, row, 'NOP', 0)
    elif kind in ('kind', 'spell'):
        row = rows[m[1]]
        if prefixed(row):
            return None
        put(raw, row, m[2], raw[row['op_at'] + 1] if kind == 'kind' else 0)
    elif kind == 'swap':
        a, b = rows[m[1]], rows[m[1] + 1]
        if prefixed(a) or prefixed(b):
            return None
        moved = []
        for row, shift in ((a, 1), (b, -1)):
            op = opcode.opmap[row['name']]
            arg = row['arg']
            if op in dis.hasjrel:
                arg -= shift * (2 // UNIT)  # keep the absolute target after moving by one instruction
                if not 0 <= arg < 256:
                    return None
            elif op in dis.hasjabs or row['name'] in ('BREAK_LOOP',):
                pass
            moved.append((row['name'], arg))
        put(raw, a, *moved[1])
        put(raw, b, *moved[0])
    else:
        raise AssertionError(m)
    return replace(code, co_code=bytes(raw))


def coverage(code):
    """Handler of every instruction from a static block-stack walk; None on conflict."""
    rows = decode(code)
    if any(r['name'] in ('SETUP_LOOP', 'BREAK_LOOP', 'CONTINUE_LOOP', 'END_FINALLY', 'BEGIN_FINALLY', 'CALL_FINALLY', 'POP_FINALLY')
           for r in rows):
        return 'unmodelled'
    state = {0: ()}
    work = [0]
    while work:
        i = work.pop()
        stack = state[i]
        row = rows[i]
        name = row['name']
        succ = []
        if name in SETUPS:
            if row['target'] is None:
                return 'bad'
            succ.append((row['target'], stack + (('handler', row['target']),)))
            succ.append((i + 1, stack + ((name, row['target']),)))
        elif name == 'POP_BLOCK':
            if not stack or stack[-1][0] == 'handler':
                return 'underflow'
            succ.append((i + 1, stack[:-1]))
        elif name == 'POP_EXCEPT':
            if not stack or stack[-1][0] != 'handler':
                return 'underflow'
            succ.append((i + 1, stack[:-1]))
        else:
            if name not in STOPS:
                succ.append((i + 1, stack))
            if opcode.opmap[name] in JUMPS and row['target'] is not None:
                succ.append((row['target'], stack))
        for j, st in succ:
            if j >= len(rows):
                continue
            if j in state:
                if state[j] != st:
                    return 'conflict'
                continue
            state[j] = st
            work.append(j)
    out = []
    for i in range(len(rows)):
        st = state.get(i)
        top = [e for e in st if e[0] != 'handler'] if st is not None else None
        out.append(None if st is None else (top[-1][1] if top else -1))
    return out


def functions(path):
    text = path.read_text(encoding='utf-8')
    lines = text.splitlines(True)
    nodes = ast.parse(text).body
    for k, node in enumerate(nodes):
        if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            end = nodes[k + 1].lineno - 1 if k + 1 < len(nodes) else len(lines)
            while end > node.lineno and not lines[end - 1].strip():
                end -= 1
            yield node.name, ''.join(lines[node.lineno - 1:end])


def tree(code):
    yield code
    for c in code.co_consts:
        if type(c) is types.CodeType:
            yield from tree(c)


def module(source, name):
    return compile(source, name, 'exec', dont_inherit=True, optimize=0)


def run_batch(driver, work, stem, name, text, muts, timeout=600):
    pieces = []
    for i in range(len(muts)):
        body = text.replace('def %s(' % name, 'def %s__m%d(' % (name, i), 1)
        pieces.append(body + '\n\n')
    mod = module(''.join(pieces), stem + '.py')
    reference = [None]
    applied = {}

    def change(c):
        i = int(c.co_name.rsplit('__m', 1)[1])
        if reference[0] is None:
            reference[0] = c
        assert c.co_code == reference[0].co_code, 'copies differ'
        fresh = apply(c, muts[i])
        applied[i] = fresh is not None
        return fresh if fresh is not None else c

    def walk(c):
        consts = tuple(walk(k) if type(k) is types.CodeType else k for k in c.co_consts)
        c = replace(c, co_consts=consts)
        return change(c) if '__m' in c.co_name else c
    mod = walk(mod)
    pyc, out = work / (stem + '.pyc'), work / (stem + '.py')
    pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12 if MINOR >= 7 else 8) + marshal.dumps(mod))
    if out.exists():
        out.unlink()
    proc = subprocess.run([str(driver), str(pyc), str(out)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    if proc.returncode not in (0, 2):
        return [dict(i=i, m=list(muts[i]), status='driver_failed', rc=proc.returncode) for i in range(len(muts))], 'driver rc %d' % proc.returncode
    unit = json.loads(proc.stdout.decode('utf-8'))
    labels = list(tree(mod))
    assert len(labels) == len(unit['code_objects']), (len(labels), len(unit['code_objects']))
    outcome = {}
    for at, (c, o) in enumerate(zip(labels, unit['code_objects'])):
        if '__m' in c.co_name:
            outcome[c.co_name] = (o['outcome'], o['reason'], c, at)
    try:
        candidate = compile(out.read_bytes(), '<k66>', 'exec', dont_inherit=True, optimize=0)
        cands = {c.co_name: c for c in tree(candidate)}
        module_status = 'compiled'
    except (SyntaxError, ValueError):
        cands = None
        module_status = 'does_not_compile'
    rows = []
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
            if cand is not None:
                detail = dict(blocks_equal=coverage(orig) == coverage(cand),
                              instructions_equal=orig.co_code == cand.co_code)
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
    p.add_argument('--chunk', type=int, default=150)
    a = p.parse_args()
    driver = a.driver.resolve()
    work = a.work / TAG
    work.mkdir(parents=True, exist_ok=True)
    results = []
    t0 = time.time()
    for seed in a.seeds:
        for name, text in functions(seed):
            if a.only and name not in a.only:
                continue
            try:
                base = [c for c in tree(module(text, '<seed>')) if c.co_name == name][0]
            except SyntaxError:
                print(TAG, seed.stem, name, 'not compilable here', flush=True)
                continue
            muts = [('none',)] + mutations(base)
            counts = {}
            for at in range(0, len(muts), a.chunk):
                part = muts[at:at + a.chunk]
                stem = '%s_%s_%d' % (seed.stem, name, at)
                run = lambda stem, name, text, part: run_batch(driver, work, stem, name, text, part)
                for rows, mstatus in run_isolated(run, stem, name, text, part):
                    for r in rows:
                        r.update(seed=seed.stem, function=name, release=TAG, module_status=mstatus)
                        r['edit'] = at + r.get('i', 0)  # I13: index into muts, stable through batch splitting
                        counts[r['status']] = counts.get(r['status'], 0) + 1
                        if r['status'] == 'verified' and r.get('opaque_child_difference'):
                            counts['verified_parent'] = counts.get('verified_parent', 0) + 1
                        if r['status'] in ('MISMATCH', 'failed', 'driver_failed', 'driver_timeout') or mstatus == 'does_not_compile':
                            print('!!', r, flush=True)
                    results.extend(rows)
            print(TAG, seed.stem, name, len(muts), counts, '%.0fs' % (time.time() - t0), flush=True)
    (work / 'summary.json').write_text(json.dumps(results, indent=1) + '\n')


if __name__ == '__main__':
    main()

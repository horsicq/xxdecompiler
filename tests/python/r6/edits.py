# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""R6: one-fact edits aimed at the facts the wave-8 Python 3.6-3.9 proofs rely on (compile only).

Extends K66's block-stack generator (k66/blockedit.py) for the proofs of K63 (provenance of
inaccessible compiler epilogues), K64 (typed-handler out-of-line else suites) and K65
(comprehensions below an opaque parent, qualified names, rotations, docstrings). Besides
K66's jump/sense/constant/line-table/block edits of the seed function, every instruction of
the function and of its child code objects is edited in one fact:

  jspell  forward JUMP_FORWARD <-> JUMP_ABSOLUTE, same target
  del     the instruction left out (jumps behind it keep their instruction)
  dup     one more copy of the instruction
  mv      the instruction exchanged with the next one (jump targets stay at their index)
  op      the opcode replaced by a neighbour of the same family (kept operand)
  arg     another operand (name/local/constant slot, count, flag or depth)
  line    one more line start on the instruction
  hdr     a header fact: stacksize + 1, unused constant, flag bit, name, variable name
  qual    a qualified-name constant of a child changed (drop/add .<locals>, other last part)
  child   any of the above applied to a code object below the function

Every copy of the seed function gets one edit; all copies of a seed run through the driver
in one module. Each copy is compared with the strict comparator (compare_code.Comparator)
against the recompiled source, honouring the driver's per-object outcomes: an opaque child is
checked through its interface only, a structured one completely. A copy whose subtree holds a
structured object that compares differently is an accepted mismatch. Nothing is imported or
executed.

    <py3x> -I -B edits.py --driver D --work W --seeds S... [--only NAME...] [--kinds K...]
"""
import argparse
import dis
import importlib.util
import json
import marshal
import opcode
import subprocess
import sys
import time
import types
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / 'k66'))
sys.path.insert(0, str(HERE.parent))
import blockedit as B  # noqa: E402
import compare_code as oracle  # noqa: E402

MINOR = sys.version_info[1]
TAG = 'py3%d' % MINOR
assert sys.version_info[0] == 3 and 6 <= MINOR <= 10, 'block-stack releases only'
OPS = opcode.opmap
JUMPS = set(dis.hasjrel) | set(dis.hasjabs)
NAME_OPS = set(dis.hasname)
LOCAL_OPS = set(dis.haslocal)
FREE_OPS = set(dis.hasfree)
# Families whose members the proofs tell apart; an edit replaces one member by another.
FAMILIES = [
    ('POP_BLOCK', 'POP_EXCEPT', 'POP_TOP', 'DUP_TOP', 'NOP', 'END_FINALLY', 'BEGIN_FINALLY', 'RERAISE'),
    ('ROT_TWO', 'ROT_THREE', 'ROT_FOUR', 'DUP_TOP', 'NOP'),
    ('RETURN_VALUE', 'POP_TOP', 'YIELD_VALUE'),
    ('STORE_FAST', 'STORE_NAME', 'STORE_GLOBAL', 'STORE_DEREF'),
    ('DELETE_FAST', 'DELETE_NAME', 'DELETE_GLOBAL', 'DELETE_DEREF'),
    ('LOAD_FAST', 'LOAD_NAME', 'LOAD_GLOBAL', 'LOAD_DEREF', 'LOAD_CLOSURE', 'LOAD_CONST'),
    ('LIST_APPEND', 'SET_ADD', 'MAP_ADD'),
    ('BUILD_LIST', 'BUILD_SET', 'BUILD_TUPLE', 'BUILD_MAP'),
    ('CALL_FUNCTION', 'CALL_FUNCTION_KW', 'CALL_METHOD', 'BUILD_TUPLE'),
    ('LOAD_ATTR', 'LOAD_METHOD', 'LOAD_NAME', 'LOAD_GLOBAL'),
    ('POP_JUMP_IF_FALSE', 'POP_JUMP_IF_TRUE', 'JUMP_IF_FALSE_OR_POP', 'JUMP_IF_TRUE_OR_POP', 'JUMP_ABSOLUTE'),
    ('JUMP_FORWARD', 'SETUP_EXCEPT', 'SETUP_FINALLY'),
    ('FOR_ITER', 'SETUP_LOOP', 'JUMP_FORWARD'),
    ('GET_ITER', 'POP_TOP', 'NOP'),
    ('RAISE_VARARGS', 'CALL_FUNCTION'),
    ('MAKE_FUNCTION', 'CALL_FUNCTION'),
]


def family(name):
    out = []
    for group in FAMILIES:
        if name in group:
            out.extend(n for n in group if n != name and n in OPS and n not in out)
    return out


def rows_of(code):
    """[name, arg, target index or None] like test_k40_legacy.decode, tolerant of prefixes."""
    return [[r['name'], r['arg'], r['target']] for r in B.decode(code)]


def assemble(rows):
    if MINOR == 10:
        from edits310 import assemble as assemble310
        return assemble310(rows)
    sys.path.insert(0, str(HERE.parent))
    from test_k40_legacy import assemble as k40_assemble
    return k40_assemble(rows)


def offsets(rows):
    out, at = [], 0
    for _, arg, _ in rows:
        out.append(at)
        at += 2 + 2 * sum(1 for shift in (8, 16, 24) if arg >> shift)
    return out


def lnotab(starts, first):
    out, address, current = bytearray(), 0, first
    for offset in sorted(starts):
        step, delta = offset - address, starts[offset] - current
        while step > 254:
            out += bytes((254, 0))
            step -= 254
        while delta > 127:
            out += bytes((step, 127))
            step, delta = 0, delta - 127
        while delta < -128:
            out += bytes((step, 128))
            step, delta = 0, delta + 128
        out += bytes((step, delta & 255))
        address, current = offset, starts[offset]
    return bytes(out)


def relined(code, old_rows, new_rows, index_map, extra=None):
    """Line table of the original line starts moved to the new instruction offsets."""
    if MINOR == 10:
        from edits310 import relined as relined310
        return relined310(code, old_rows, new_rows, index_map, extra)
    old_off, new_off = offsets(old_rows), offsets(new_rows)
    starts = {}
    by_offset = {o: i for i, o in enumerate(old_off)}
    for offset, line in dis.findlinestarts(code):
        i = by_offset.get(offset)
        if i is None:
            return None
        j = index_map(i)
        if j is None or j >= len(new_rows):
            continue
        if new_off[j] not in starts:
            starts[new_off[j]] = line
    if extra is not None:
        starts[new_off[extra]] = max(dict(dis.findlinestarts(code)).values()) + 1
    return lnotab(starts, code.co_firstlineno)


def reassembled(code, rows, index_map):
    try:
        raw = assemble(rows)
    except (AssertionError, KeyError, ValueError):
        return None
    table = relined(code, rows_of(code), rows, index_map)
    if table is None:
        return None
    return B.replace(code, co_code=raw, **{'co_linetable' if MINOR == 10 else 'co_lnotab': table})


def code_children(code):
    return [k for k, value in enumerate(code.co_consts) if type(value) is types.CodeType]


def local_mutations(code):
    """Edits of one code object (without K66's kinds)."""
    rows = rows_of(code)
    out = []
    for i, (name, arg, target) in enumerate(rows):
        op = OPS[name]
        if name in ('JUMP_FORWARD', 'JUMP_ABSOLUTE') and target is not None and target > i:
            out.append(('jspell', i))
        out.append(('del', i))
        out.append(('dup', i))
        if i + 1 < len(rows):
            out.append(('mv', i))
        for other in family(name):
            out.append(('op', i, other))
        values = []
        if op in NAME_OPS:
            values = range(len(code.co_names))
        elif op in LOCAL_OPS:
            values = range(len(code.co_varnames))
        elif op in FREE_OPS:
            values = range(len(code.co_cellvars) + len(code.co_freevars))
        elif name == 'LOAD_CONST':
            values = range(len(code.co_consts))
        elif name in ('CALL_FUNCTION', 'CALL_FUNCTION_KW', 'CALL_METHOD', 'BUILD_LIST', 'BUILD_SET', 'BUILD_TUPLE',
                      'BUILD_MAP', 'UNPACK_SEQUENCE', 'LIST_APPEND', 'SET_ADD', 'MAP_ADD', 'RAISE_VARARGS'):
            values = [v for v in (arg - 1, arg + 1) if v >= 0]
        elif name == 'MAKE_FUNCTION':
            values = [v for v in (0, 1, 2, 4, 8, 9) if v != arg]
        elif name in ('COMPARE_OP',):
            values = [v for v in (arg ^ 1, 10) if v != arg]
        elif name == 'RERAISE':
            values = [1]
        for v in values:
            if v != arg and v < 256:
                out.append(('arg', i, v))
        out.append(('line', i))
    out.append(('hdr', 'stack'))
    out.append(('hdr', 'const'))
    for bit in (0x2, 0x10, 0x20, 0x4):
        out.append(('hdr', 'flag', bit))
    if code.co_name.startswith('<'):
        for other in ('<listcomp>', '<setcomp>', '<dictcomp>', '<genexpr>', '<lambda>'):
            if other != code.co_name:
                out.append(('hdr', 'name', other))
    if code.co_varnames:
        out.append(('hdr', 'var0'))
    for k in code_children(code):
        child = code.co_consts[k]
        for variant in ('drop', 'add', 'last'):
            out.append(('qual', k, variant))
        for m in local_mutations(child):
            out.append(('child', k) + m)
        for m in B.mutations(child):
            out.append(('child', k, 'k66') + m)
    return out


def mutations(code):
    seen, unique = set(), []
    for m in [('k66',) + m for m in B.mutations(code)] + local_mutations(code):
        if m not in seen:
            seen.add(m)
            unique.append(m)
    return unique


def qualname_variant(text, variant):
    head, _, last = text.rpartition('.')
    if variant == 'drop':
        return text.replace('.<locals>', '', 1) if '.<locals>' in text else None
    if variant == 'add':
        return (head + '.<locals>.' + last) if head else None
    return (head + '.' if head else '') + ('<setcomp>' if last != '<setcomp>' else '<listcomp>')


def apply_local(code, m):
    kind = m[0]
    if kind == 'k66':
        return B.apply(code, m[1:])
    if kind == 'child':
        k, inner = m[1], m[2:]
        consts = list(code.co_consts)
        if k >= len(consts) or type(consts[k]) is not types.CodeType:
            return None
        fresh = apply_local(consts[k], inner)
        if fresh is None:
            return None
        consts[k] = fresh
        return B.replace(code, co_consts=tuple(consts))
    if kind == 'qual':
        k, variant = m[1], m[2]
        child = code.co_consts[k]
        # The qualified-name constant follows the code constant at the creation site.
        rows = rows_of(code)
        for i, (name, arg, _) in enumerate(rows):
            if name == 'LOAD_CONST' and arg == k and i + 1 < len(rows) and rows[i + 1][0] == 'LOAD_CONST':
                slot = rows[i + 1][1]
                text = code.co_consts[slot]
                if type(text) is not str:
                    return None
                fresh = qualname_variant(text, variant)
                if fresh is None or fresh == text:
                    return None
                consts = list(code.co_consts)
                consts[slot] = fresh
                return B.replace(code, co_consts=tuple(consts))
        del child
        return None
    if kind == 'hdr':
        what = m[1]
        if what == 'stack':
            return B.replace(code, co_stacksize=code.co_stacksize + 1)
        if what == 'const':
            return B.replace(code, co_consts=code.co_consts + (99991,))
        if what == 'flag':
            return B.replace(code, co_flags=code.co_flags ^ m[2])
        if what == 'name':
            return B.replace(code, co_name=m[2])
        if what == 'var0':
            names = list(code.co_varnames)
            names[0] = names[0] + '_r6' if names[0] != '.0' else '.1'
            return B.replace(code, co_varnames=tuple(names))
        raise AssertionError(m)
    rows = rows_of(code)
    if any(r['op_at'] != r['offset'] for r in B.decode(code)) and kind in ('del', 'dup', 'mv'):
        return None
    i = m[1]
    if i >= len(rows):
        return None
    if kind == 'jspell':
        rows[i][0] = 'JUMP_ABSOLUTE' if rows[i][0] == 'JUMP_FORWARD' else 'JUMP_FORWARD'
        return reassembled(code, rows, lambda j: j)
    if kind == 'op':
        name = m[2]
        op = OPS[name]
        if (op in JUMPS) != (OPS[rows[i][0]] in JUMPS):
            if op in JUMPS:
                return None
            rows[i][2] = None
        if op < opcode.HAVE_ARGUMENT:
            rows[i][1] = 0
        rows[i][0] = name
        return reassembled(code, rows, lambda j: j)
    if kind == 'arg':
        rows[i][1] = m[2]
        return reassembled(code, rows, lambda j: j)
    if kind == 'del':
        if len(rows) < 2:
            return None
        rows = rows[:i] + rows[i + 1:]
        for row in rows:
            if row[2] is not None and row[2] > i:
                row[2] -= 1
        if any(row[2] is not None and row[2] >= len(rows) for row in rows):
            return None
        return reassembled(code, rows, lambda j: None if j == i else j - (j > i))
    if kind == 'dup':
        rows = rows[:i + 1] + [rows[i][:]] + rows[i + 1:]
        for row in rows:
            if row[2] is not None and row[2] > i:
                row[2] += 1
        return reassembled(code, rows, lambda j: j + (j > i))
    if kind == 'mv':
        rows[i], rows[i + 1] = rows[i + 1], rows[i]
        return reassembled(code, rows, lambda j: j)
    if kind == 'line':
        try:
            raw = assemble(rows)
        except (AssertionError, KeyError, ValueError):
            return None
        if raw != code.co_code:
            return None
        table = relined(code, rows, rows, lambda j: j, extra=i)
        return None if table is None else B.replace(code, **{'co_linetable' if MINOR == 10 else 'co_lnotab': table})
    raise AssertionError(m)


def apply(code, m):
    if m[0] == 'none':
        return code
    try:
        return apply_local(code, m)
    except (ValueError, TypeError, OverflowError):
        return None  # the edited fields do not form a code object


def subtree_outcomes(outcomes, path):
    return {p: o for p, o in outcomes.items() if p == path or p.startswith(path + ':')}


def judge(orig, cand, path, outcomes):
    """Strict comparison of one copy and its subtree, honouring the per-object outcomes."""
    sub = subtree_outcomes(outcomes, path)
    if all(v != 'structured' for v in sub.values()):
        return 'fallback', None
    if cand is None:
        return 'MISMATCH', 'missing'
    comparator = oracle.Comparator(outcomes)
    try:
        reason = comparator.code(orig, cand, path, 1)
    except oracle.InvalidCode as exc:
        return 'MISMATCH', 'invalid: %s' % exc
    known = {row['path'] for row in comparator.objects}
    for p, o in sub.items():
        if p not in known and o == 'structured':
            reason = reason or p + ': structured object hidden inside opaque body'
    if reason:
        return 'MISMATCH', reason
    return ('verified' if all(v == 'structured' for v in sub.values()) else 'partial'), None


def run_batch(driver, work, stem, name, text, muts):
    pieces = []
    for i in range(len(muts)):
        pieces.append(text.replace('def %s(' % name, 'def %s__m%d(' % (name, i), 1) + '\n\n')
    mod = B.module(''.join(pieces), stem + '.py')
    applied = {}

    def change(c):
        i = int(c.co_name.rsplit('__m', 1)[1])
        fresh = apply(c, muts[i])
        applied[i] = fresh is not None
        return fresh if fresh is not None else c

    def walk(c, top):
        consts = tuple(walk(k, False) if type(k) is types.CodeType else k for k in c.co_consts)
        c = B.replace(c, co_consts=consts)
        return change(c) if not top and '__m' in c.co_name and c.co_name.startswith(name + '__m') else c
    mod = walk(mod, True)
    pyc, out = work / (stem + '.pyc'), work / (stem + '.py')
    pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12 if MINOR >= 7 else 8) + marshal.dumps(mod))
    if out.exists():
        out.unlink()
    proc = subprocess.run([str(driver), str(pyc), str(out)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=600,
                          creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    if proc.returncode not in (0, 2):
        # Exit 1 with a 'unit:' diagnostic is a whole-input refusal, not a crash.
        status = 'unit_refused' if proc.returncode == 1 and proc.stderr.startswith(b'unit:') else 'driver_failed'
        return [dict(i=i, m=list(muts[i]), status=status, rc=proc.returncode, outcomes=None) for i in range(len(muts))], 'driver rc %d' % proc.returncode
    unit = json.loads(proc.stdout.decode('utf-8'))
    outcomes = oracle.comparison_outcomes(mod, unit)
    reasons = {}
    for path, entry in zip(list(outcomes), unit['code_objects']):
        reasons[path] = entry.get('reason')
    try:
        candidate = compile(out.read_bytes(), '<r6>', 'exec', dont_inherit=True, optimize=0)
        cands = {c.co_name: c for c in candidate.co_consts if type(c) is types.CodeType}
        module_status = 'compiled'
    except (SyntaxError, ValueError):
        cands = {}
        module_status = 'does_not_compile'
    rows = []
    for k, c in enumerate(mod.co_consts):
        if type(c) is not types.CodeType or '__m' not in c.co_name:
            continue
        i = int(c.co_name.rsplit('__m', 1)[1])
        if not applied.get(i):
            continue
        path = '<module>: co_consts[%d] -> %s' % (k, c.co_name)
        status, why = judge(c, cands.get(c.co_name), path, outcomes)
        sub = subtree_outcomes(outcomes, path)
        first_reason = next((reasons[p] for p in sub if reasons.get(p)), '')
        rows.append(dict(i=i, m=list(muts[i]), status=status, reason=why or first_reason,
                         outcomes={p[len(path):] or '.': o for p, o in sub.items()}))
    return rows, module_status


def module_seed(driver, work, seed, kinds):
    """Edits of a whole module (its own instructions and every code object below it), one pyc each."""
    root = B.module(seed.read_text(encoding='utf-8'), seed.name)
    muts = [('none',)] + [m for m in mutations(root) if not kinds or head(m) in kinds]
    rows, counts = [], {}
    for index, m in enumerate(muts):
        mutant = apply(root, m)
        if mutant is None:
            continue
        pyc, out = work / ('%s_module_%d.pyc' % (seed.stem, index)), work / ('%s_module_%d.py' % (seed.stem, index))
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12 if MINOR >= 7 else 8) + marshal.dumps(mutant))
        if out.exists():
            out.unlink()
        proc = subprocess.run([str(driver), str(pyc), str(out)], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=600,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        row = dict(index=index, m=list(m), seed=seed.stem, function='<module>', release=TAG)
        if proc.returncode == 1 and proc.stderr.startswith(b'unit:'):
            row.update(status='unit_refused', reason=proc.stderr.decode('utf-8', 'replace').strip())
        elif proc.returncode not in (0, 2):
            row.update(status='driver_failed', reason='rc %d' % proc.returncode)
        else:
            unit = json.loads(proc.stdout.decode('utf-8'))
            outcomes = oracle.comparison_outcomes(mutant, unit)
            try:
                candidate = compile(out.read_bytes(), '<r6>', 'exec', dont_inherit=True, optimize=0)
                cmp = oracle.compare_objects(mutant, candidate, outcomes)
                status = {'mismatch': 'MISMATCH', 'verified': 'verified', 'incomplete': 'partial'}[cmp['status']]
                if status == 'partial' and not any(v == 'structured' for v in outcomes.values()):
                    status = 'fallback'
                row.update(status=status, reason=cmp['reason'] or next((o['reason'] for o in unit['code_objects'] if o['reason']), ''))
            except (SyntaxError, ValueError) as exc:
                row.update(status='MISMATCH', reason='does_not_compile: %s' % exc)
            row['outcomes'] = [o['outcome'] for o in unit['code_objects']]
        counts[row['status']] = counts.get(row['status'], 0) + 1
        if row['status'] in ('MISMATCH', 'driver_failed'):
            print('!!', json.dumps(row), flush=True)
        rows.append(row)
    print(TAG, seed.stem, '<module>', len(muts), counts, flush=True)
    return rows


def head(m):
    while m and m[0] == 'child':
        m = m[2:]
    return m[0]


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--module', action='store_true', help='edit whole seed modules, one pyc per edit')
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--seeds', type=Path, nargs='+', required=True)
    p.add_argument('--only', nargs='*')
    p.add_argument('--kinds', nargs='*', help='keep only edits whose first field (after child/k) is one of these')
    p.add_argument('--chunk', type=int, default=150)
    a = p.parse_args()
    driver = a.driver.resolve()
    work = a.work / TAG
    work.mkdir(parents=True, exist_ok=True)
    results, t0 = [], time.time()
    if a.module:
        for seed in a.seeds:
            results.extend(module_seed(driver, work, seed, a.kinds))
        (work / 'summary.json').write_text(json.dumps(results, indent=1) + '\n')
        return
    for seed in a.seeds:
        for name, text in B.functions(seed):
            if a.only and name not in a.only:
                continue
            try:
                base = [c for c in B.tree(B.module(text, '<seed>')) if c.co_name == name][0]
            except SyntaxError:
                print(TAG, seed.stem, name, 'not compilable here', flush=True)
                continue
            muts = mutations(base)
            if a.kinds:
                muts = [m for m in muts if head(m) in a.kinds]
            counts = {}
            control, _ = run_batch(driver, work, '%s_%s_control' % (seed.stem, name), name, text, [('none',)])
            reference = (control[0]['status'], control[0]['outcomes'])
            control[0].update(seed=seed.stem, function=name, release=TAG, module_status='control', index=-1)
            results.append(control[0])
            pending = [list(range(at, min(at + a.chunk, len(muts)))) for at in range(0, len(muts), a.chunk)]
            while pending:
                group = pending.pop()
                part = [('none',)] + [muts[j] for j in group]
                stem = '%s_%s_%d_%d' % (seed.stem, name, group[0], len(group))
                rows, mstatus = run_batch(driver, work, stem, name, text, part)
                head_row = next((r for r in rows if r['i'] == 0), None)
                # An edit that changes the whole unit (damaged input, raw mode) is isolated by bisection.
                if (not head_row or (head_row['status'], head_row.get('outcomes')) != reference or mstatus != 'compiled') and len(group) > 1:
                    half = len(group) // 2
                    pending.extend([group[:half], group[half:]])
                    continue
                for r in rows:
                    if r['i'] == 0:
                        continue
                    r['index'] = group[r['i'] - 1]
                    r['isolated'] = len(group) == 1
                    r.update(seed=seed.stem, function=name, release=TAG, module_status=mstatus)
                    counts[r['status']] = counts.get(r['status'], 0) + 1
                    if r['status'] in ('MISMATCH', 'driver_failed') or mstatus == 'does_not_compile':
                        print('!!', json.dumps(r), flush=True)
                    results.append(r)
            print(TAG, seed.stem, name, len(muts), 'control', reference[0], counts, '%.0fs' % (time.time() - t0), flush=True)
    (work / 'summary.json').write_text(json.dumps(results, indent=1) + '\n')


if __name__ == '__main__':
    main()

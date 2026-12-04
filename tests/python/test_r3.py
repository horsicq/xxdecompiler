# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""R3 negative tests for the K52 protected-suite proofs (compile only).

Each case is a real compiled code object of the running interpreter edited in
exactly one fact (one jump target, one exception-table entry or one constant
index) while it stays well formed. Before R3 every one of them was printed as
structured source that does not compile back to the input. The mutated
function must now be a named fallback or verify strictly; the unmutated
control next to it keeps its recovery. Inputs and outputs are never imported
or executed."""
import argparse, dis, importlib.util, json, marshal, opcode, subprocess, sys, types
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import test_proof_gaps as bytecode

MINOR = sys.version_info[1]
UNCONDITIONAL = ('JUMP_FORWARD', 'JUMP_BACKWARD', 'JUMP_ABSOLUTE', 'JUMP_BACKWARD_NO_INTERRUPT')

PRE_BRANCH = '''def pre_branch(flag, root, quiet, cache):
    if flag:
        root.touch()
    with quiet(OSError):
        return root.stat().modified
    cache.clear()
'''
EARLY = '''def early(state, link):
    try:
        if state == 1:
            link.open()
            return
        link.flush()
    except OSError:
        link.reset()
        raise
'''
NEST = '''def nest(a):
    try:
        try:
            a.x()
            a.y()
        except KeyError:
            a.r()
        a.z()
    except OSError:
        a.e()
'''


def op_at(row):
    return row['end'] - 2 - 2 * bytecode.caches(opcode.opmap[row['name']])


def retarget(body, rows, index, target_index):
    """rows[index] jumps to rows[target_index]; None when the encoding would change size."""
    row, target = rows[index], rows[target_index]['offset']
    name, op = row['name'], opcode.opmap[row['name']]
    if op_at(row) != row['offset']:
        return None
    if op in dis.hasjabs and MINOR == 10:
        new, arg = name, target // 2
    else:
        forward = target >= row['end']
        new = name
        if forward and 'BACKWARD' in name:
            new = name.replace('BACKWARD', 'FORWARD')
        elif not forward and 'FORWARD' in name:
            new = name.replace('FORWARD', 'BACKWARD')
        elif not forward and 'BACKWARD' not in name:
            return None
        if new not in opcode.opmap or bytecode.caches(opcode.opmap[new]) != bytecode.caches(op):
            return None
        arg = (target - row['end']) // 2 if forward else (row['end'] - target) // 2
    if not 0 <= arg < 256:
        return None
    raw = bytearray(body.co_code)
    raw[op_at(row)], raw[op_at(row) + 1] = opcode.opmap[new], arg
    return body.replace(co_code=bytes(raw))


def conditional(rows):
    return [i for i, r in enumerate(rows) if r['target'] is not None and 'IF' in r['name']]


def owners(body, rows):
    entries = bytecode.table_parse(body.co_exceptiontable)
    out = []
    for r in rows:
        at = op_at(r)
        out.append(next((tuple(e[2:]) for e in entries if e[0] <= at < e[1]), None))
    return entries, out


# --- K52 try_tail -----------------------------------------------------------

def handler_joins_marker(body):
    """The handler's exit joins the marker NOP that the suite's test jumps to."""
    rows = bytecode.decode(body)
    tests = conditional(rows)
    if not tests or rows[rows[tests[0]]['target']]['name'] != 'NOP':
        return None
    pop = next(i for i, r in enumerate(rows) if r['name'] == 'POP_EXCEPT')
    exit_jump = next(i for i, r in enumerate(rows) if i > pop and r['name'] in UNCONDITIONAL)
    return retarget(body, rows, exit_jump, rows[tests[0]]['target'])


def single_edge_join(body):
    """`if not a or b:` instead of nested tests: one edge joins behind the suite."""
    rows = bytecode.decode(body)
    tests = conditional(rows)
    if len(tests) < 2 or rows[tests[0]]['target'] != rows[tests[1]]['target']:
        return None
    return retarget(body, rows, tests[0], tests[1] + 1)


def nested_single_edge(body):
    """The inner test jumps to the arm's return: one edge left at the join."""
    rows = bytecode.decode(body)
    tests = conditional(rows)
    if len(tests) < 2 or rows[tests[0]]['target'] != rows[tests[1]]['target']:
        return None
    ret = next(i for i, r in enumerate(rows) if i > tests[1] and r['name'] in ('RETURN_CONST', 'LOAD_CONST'))
    return retarget(body, rows, tests[1], ret)


def unprotected_else(body):
    """The second piece of the try suite loses its entry: an else suite without marker."""
    entries = bytecode.table_parse(body.co_exceptiontable)
    pieces = [i for i, e in enumerate(entries) if not e[4]]
    if len(pieces) < 2 or entries[pieces[0]][2] != entries[pieces[1]][2]:
        return None
    del entries[pieces[1]]
    return body.replace(co_exceptiontable=bytecode.table_build(entries))


# --- K52 with_return_resume / epilogue jump -----------------------------------

def epilogue_jump(rows):
    for i, r in enumerate(rows):
        if r['name'] == 'JUMP_FORWARD' and i >= 3 and [x['name'] for x in rows[i - 3:i]] == ['POP_EXCEPT', 'POP_TOP', 'POP_TOP']:
            return i
    return None


def outer_join(where):
    def change(body):
        rows = bytecode.decode(body)
        jump = epilogue_jump(rows)
        if jump is None:
            return None
        target = {'epilogue': jump, 'statement': rows[jump]['target'], 'final': len(rows) - 1}[where]
        return retarget(body, rows, conditional(rows)[0], target)
    return change


# --- K52 with_nested_exit ---------------------------------------------------

def return_constant(body):
    """The implicit `return None` behind the exit call returns 1 instead."""
    rows = bytecode.decode(body)
    last = next((r for r in rows if r['name'] == 'RETURN_CONST'), None)
    if last is None or body.co_consts[last['arg']] is not None or 1 not in body.co_consts:
        return None
    raw = bytearray(body.co_code)
    raw[op_at(last) + 1] = body.co_consts.index(1)
    return body.replace(co_code=bytes(raw))


# --- holes in a protected body ----------------------------------------------

def enclosing_hole(body):
    """The first call of the innermost try body unwinds to an enclosing handler instead."""
    rows = bytecode.decode(body)
    entries, own = owners(body, rows)
    starts = {r['offset']: i for i, r in enumerate(rows)}
    call = next((i for i, r in enumerate(rows) if r['name'] == 'CALL' and own[i] and not own[i][2]), None)
    if call is None:
        return None
    # The try statement's own protection: the entry that covers the unwind
    # block of its handler (handler -> unwind -> enclosing handler).
    unwind = own[starts[own[call][0]]]
    enclosing = unwind and starts.get(unwind[0]) is not None and own[starts[unwind[0]]]
    if not enclosing:
        return None
    outer = [enclosing]
    a, b = op_at(rows[call]), rows[call]['end']
    fresh = []
    for e in entries:
        if e[1] <= a or e[0] >= b:
            fresh.append(e)
            continue
        if e[0] < a:
            fresh.append([e[0], a] + e[2:])
        if b < e[1]:
            fresh.append([b, e[1]] + e[2:])
    fresh.append([a, b] + list(outer[0]))
    return body.replace(co_exceptiontable=bytecode.table_build(sorted(fresh)))


K52 = HERE / 'k52/src'
CASES = [
    # name, source (path or text), function, change, first minor
    ('try_handler_joins_marker', K52 / 'try_tails.py', 'guarded_insert', handler_joins_marker, 12),
    ('try_single_edge_join', K52 / 'try_tails.py', 'recall_selection', single_edge_join, 11),
    ('try_nested_single_edge', K52 / 'try_tails.py', 'recall_selection', nested_single_edge, 11),
    ('try_unprotected_else', EARLY, 'early', unprotected_else, 11),
    ('with_outer_join_epilogue', PRE_BRANCH, 'pre_branch', outer_join('epilogue'), 12),
    ('with_outer_join_statement', PRE_BRANCH, 'pre_branch', outer_join('statement'), 12),
    ('with_outer_join_final', PRE_BRANCH, 'pre_branch', outer_join('final'), 12),
    ('with_nested_return_constant', K52 / 'with_exits.py', 'count_up', return_constant, 12),
    ('with_try_body_hole', K52 / 'with_exits.py', 'write_quietly', enclosing_hole, 11),
    ('nested_try_body_hole', NEST, 'nest', enclosing_hole, 11),
    ('finally_try_body_hole', K52 / 'finally_nested.py', 'guarded_step', enclosing_hole, 11),
]
CONTROLS = {'pre_branch': PRE_BRANCH, 'early': EARLY, 'nest': NEST}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows, problems = {}, []

    def run(name, code, function):
        pyc, out = a.work / (name + '.pyc'), a.work / (name + '.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code))
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(out)], capture_output=True, timeout=60,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        compile(out.read_bytes(), name, 'exec', dont_inherit=True, optimize=0)
        result = oracle.compare_paths(pyc, out, unit=unit)
        verified = sum(o['status'] == 'verified' for o in result['code_objects'])
        if result['status'] not in ('verified', 'incomplete') or verified != unit['structured'] or unit['failed']:
            problems.append('%s: structured without proof: %s %s' % (name, result['status'], result.get('reason', '')))
        row = next(o for o in unit['code_objects'] if o['qualified_name'] == function)
        if row['outcome'] == 'fallback' and not row['reason']:
            problems.append('%s: fallback without a reason' % name)
        rows[name] = dict(outcome=row['outcome'], reason=row['reason'], comparison=result['status'])
        return row['outcome']

    def load(source):
        text = source.read_bytes() if isinstance(source, Path) else source
        return bytecode.module(text, source.name if isinstance(source, Path) else '<r3>')

    for name, text in CONTROLS.items():
        if run('control_' + name, load(text), name) != 'structured':
            problems.append('control lost: ' + name)
    for name, source, function, change, minimum in CASES:
        if MINOR < minimum:
            rows[name] = 'not applicable'
            continue
        seen = []
        def guarded(body):
            fresh = change(body)
            seen.append(fresh is not None)
            return fresh if fresh is not None else body
        code = bytecode.rebuild(load(source), function, guarded)
        if seen != [True]:
            problems.append('%s: shape not found (%s)' % (name, seen))
            continue
        run(name, code, function)
    (a.work / 'summary.json').write_text(json.dumps(dict(release=tag, cases=rows, problems=problems), indent=2) + '\n')
    print(tag, json.dumps({k: (v if isinstance(v, str) else v['outcome']) for k, v in rows.items()}))
    for problem in problems:
        print('PROBLEM', problem)
    return 1 if problems else 0


if __name__ == '__main__':
    raise SystemExit(main())

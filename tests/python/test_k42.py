# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K42 compile-only fixtures and hand-mutated counterexamples (3.10-3.13).

Proofs covered: identical implicit-exit copies (3.10/3.11), positive identity/membership
for-body suites ending in break, threaded last nested tests (3.12), value returns inside
nested loops, rotated `while x is (not) None` loops (3.12/3.13) and the late empty tuple
of keyword-only expanded calls. Every fixture must be complete and strictly verified and
match its snapshot; every mutation must be refused (fallback with a reason) or verify
strictly. Nothing is executed or imported: sources are compiled, outputs are compared.
"""
import argparse
import collections
import json
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_proof_gaps import decode, recode, rebuild
from test_branches import write

MINOR = sys.version_info[1]


def patch(code, offset, op_name=None, arg=None):
    """Same-length co_code edit that keeps the line table."""
    import opcode
    raw = bytearray(code.co_code)
    if op_name is not None:
        raw[offset] = opcode.opmap[op_name]
    if arg is not None:
        assert 0 <= arg < 256
        raw[offset + 1] = arg
    return code.replace(co_code=bytes(raw))


def offsets(code, name):
    import dis
    return [i.offset for i in dis.get_instructions(code) if i.opname == name]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    counts = collections.Counter()
    rows = []

    def check(name, code, refused=None, snapshot=None, complete=False, allow_verified=False):
        pyc = args.work/(name + '.pyc')
        output = args.work/(name + '.py')
        write(pyc, code)
        proc = subprocess.run([str(args.driver.resolve()), str(pyc), str(output)], capture_output=True, timeout=30,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        assert not unit['failed'], (name, unit)
        result = oracle.compare_paths(pyc, output, unit=unit)
        assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
        assert unit['structured'] == sum(r['status'] == 'verified' for r in result['code_objects']), (name, unit, result)
        assert all(o['reason'] for o in unit['code_objects'] if o['outcome'] == 'fallback'), (name, unit)
        if refused is not None:
            objects = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == refused]
            assert objects, (name, refused, unit)
            if allow_verified and all(o['outcome'] == 'structured' for o in objects):
                # The mutated program has another faithful spelling: the
                # invariant above already proved every structured object.
                counts['counterexamples_verified'] += 1
            else:
                assert all(o['outcome'] == 'fallback' for o in objects), (name, refused, unit)
                counts['counterexamples'] += 1
        elif snapshot or complete:
            assert unit['complete'] and result['status'] == 'verified', (name, unit, result)
            if snapshot:
                if args.update_snapshots:
                    snapshot.parent.mkdir(parents=True, exist_ok=True)
                    snapshot.write_bytes(output.read_bytes())
                assert output.read_bytes() == snapshot.read_bytes(), ('snapshot differs', name, tag)
            counts['fixtures' if snapshot else 'controls'] += 1
        counts['verified_objects'] += unit['structured']
        rows.append(dict(name=name, unit=unit, comparison=result))
        return unit

    seeds = {}
    for path in sorted((HERE/'k42/src').glob('*.py')):
        code = compile(path.read_bytes(), 'k42/' + path.name, 'exec', dont_inherit=True, optimize=0)
        seeds[path.stem] = code
        check(path.stem, code, snapshot=HERE/'k42/expected'/tag/path.name)

    def function(module, name):
        for c in module.co_consts:
            if type(c) is types.CodeType:
                if c.co_name == name:
                    return c
                found = function(c, name)
                if found is not None:
                    return found
        return None

    # 1. Implicit-exit copies (3.10/3.11). A copy whose constant differs is not
    # the same exit: the nested jump must not be redirected to the arm's copy.
    if MINOR in (10, 11):
        def other_constant(code):
            copies = offsets(code, 'LOAD_CONST')
            none = code.co_consts.index(None)
            other = next(i for i, v in enumerate(code.co_consts) if v is not None and type(v) is not types.CodeType)
            return patch(code, copies[-1], arg=other) if code.co_consts[none] is None else code
        check('clone_other_constant', rebuild(seeds['clone_exits'], 'refresh', other_constant), refused='refresh')
        # Copies entered from a different stack prefix (a jump from inside a for
        # body to the copy after the arm) fail the dataflow revalidation.
        def loop_exit(code):
            for_iter = offsets(code, 'FOR_ITER')[0]
            rows = decode(code)
            index = next(i for i, r in enumerate(rows) if r['offset'] == for_iter)
            exits = [i for i, r in enumerate(rows) if r['name'] == 'LOAD_CONST' and i > index]
            pops = [i for i, r in enumerate(rows) if r['name'].startswith('POP_JUMP') and r['name'].endswith('IF_TRUE') and i > index]
            rows[pops[0]]['name'] = rows[pops[0]]['name'].replace('IF_TRUE', 'IF_FALSE')
            rows[pops[0]]['target'] = exits[-1]
            return recode(code, rows)
        check('clone_loop_prefix', rebuild(seeds['clone_exits'], 'notify', loop_exit), refused='notify')
        # An explicit `return None` carries its own line: it is not an implicit
        # copy and must stay explicit (or the object falls back).
        explicit = compile('''def f(why, frame, keep):
    if why == 'call':
        name = frame.name
        if name:
            module = keep(name)
            if module is not None:
                ignore = keep(module)
                if not ignore:
                    return module
        else:
            return None
''', '<explicit-none>', 'exec', dont_inherit=True)
        check('clone_explicit_return', explicit, refused='f')
        counts['release_cases'] += 3
    else:
        counts['mutation_not_applicable'] += 3

    # 2. Positive suite ending in break (3.12+). A break retargeted to the loop
    # end falls into the iterator cleanup: the suite no longer leaves the body.
    if MINOR >= 12:
        control = rebuild(seeds['positive_break'], 'report_first', lambda code: recode(code, decode(code)))
        check('positive_break_no_locations', control, complete=True)
        def into_end(code):
            rows = decode(code)
            end = next(i for i, r in enumerate(rows) if r['name'] == 'END_FOR')
            forward = next(i for i, r in enumerate(rows) if r['name'] == 'JUMP_FORWARD')
            rows[forward]['target'] = end
            return recode(code, rows)
        check('positive_break_into_end', rebuild(seeds['positive_break'], 'report_first', into_end), refused='report_first')
        counts['release_cases'] += 1
    else:
        counts['mutation_not_applicable'] += 1

    # 3. Threaded join (3.12). An escaping arm edge aimed one op past the join
    # is not the if/else join.
    if MINOR == 12:
        def past_join(code):
            rows = decode(code)
            tests = [i for i, r in enumerate(rows) if r['name'] == 'POP_JUMP_IF_FALSE']
            arm = tests[2]
            rows[arm]['target'] = rows[arm]['target'] + 1
            return recode(code, rows)
        check('threaded_past_join', rebuild(seeds['threaded_join'], 'scan_two', past_join), refused='scan_two')
        counts['release_cases'] += 1
    else:
        counts['mutation_not_applicable'] += 1

    # 4. Nested-loop return: one iterator pop replaced by NOPs leaves an extra
    # stack item; the return must not be printed.
    def drop_pop(code):
        swaps = offsets(code, 'SWAP') or offsets(code, 'ROT_TWO')
        pops = [o for o in offsets(code, 'POP_TOP') if o > swaps[0]]
        code = patch(code, swaps[0], 'NOP', 0)
        return patch(code, pops[0], 'NOP', 0)
    check('nested_return_missing_pop', rebuild(seeds['nested_return'], 'find_value', drop_pop), refused='find_value')
    counts['release_cases'] += 1

    # 5. Rotated None loop (3.12/3.13): a latch that tests another attribute is
    # not a clone of the entry test.
    if MINOR >= 12:
        def other_attribute(code):
            rows = decode(code)
            attrs = [i for i, r in enumerate(rows) if r['name'] == 'LOAD_ATTR']
            names = code.co_names + ('k42_other',)
            rows[attrs[-1]]['arg'] = (len(names) - 1) << 1 if MINOR >= 12 else len(names) - 1
            return recode(code, rows, co_names=names)
        check('rotated_none_other_latch', rebuild(seeds['rotated_none'], 'outermost', other_attribute), refused='outermost')
        counts['release_cases'] += 1
    else:
        counts['mutation_not_applicable'] += 1

    # 6. Late empty tuple: when () is not the last pool slot its allocation is
    # not the post-codegen fold; the object must fall back.
    def tuple_first(code):
        consts = list(code.co_consts)
        empty = consts.index(())
        moved = [consts[0], ()] + [v for i, v in enumerate(consts) if i not in (0, empty)]
        remap = {old: moved.index(v) if v != () else 1 for old, v in enumerate(consts)}
        rows = decode(code)
        for r in rows:
            if r['name'] in ('LOAD_CONST', 'RETURN_CONST'):
                r['arg'] = remap[r['arg']]
        return recode(code, rows, co_consts=tuple(moved))
    check('late_tuple_not_last', rebuild(seeds['late_tuple'], 'build', tuple_first), refused='build')
    counts['release_cases'] += 1

    # 7. Negated chain: the two failure suites must be the same code. A copy
    # that loads another global is a different program.
    def other_global(code):
        rows = decode(code)
        loads = [i for i, r in enumerate(rows) if r['name'] == 'LOAD_GLOBAL']
        names = code.co_names + ('k42_other',)
        shift = 1 if MINOR >= 11 else 0
        rows[loads[-1]]['arg'] = ((len(names) - 1) << shift) | (rows[loads[-1]]['arg'] & shift)
        return recode(code, rows, co_names=names)
    check('negated_chain_other_copy', rebuild(seeds['negated_chain'], 'check_month', other_global), refused='check_month')
    # The stub (3.13) or the first copy must not run into the cleanup POP_TOP.
    def into_cleanup(code):
        rows = decode(code)
        pop = next(i for i, r in enumerate(rows) if r['name'] == 'POP_TOP')
        jumps = [i for i, r in enumerate(rows) if r['name'] in ('JUMP_FORWARD', 'JUMP_ABSOLUTE') and i < pop]
        if not jumps:
            return None
        rows[jumps[0]]['target'] = pop
        return recode(code, rows)
    changed = into_cleanup(next(c for c in seeds['negated_chain'].co_consts if type(c) is types.CodeType and c.co_name == 'check_month'))
    if changed is not None:
        check('negated_chain_stub_cleanup', rebuild(seeds['negated_chain'], 'check_month', lambda code: changed), refused='check_month')
    else:
        counts['mutation_not_applicable'] += 1

    # 8. Compound rotated while: a cloned latch that reads another attribute
    # is not the entry condition.
    def other_latch(code):
        rows = decode(code)
        subs = [i for i, r in enumerate(rows) if r['name'] in ('BINARY_SUBSCR',)]
        # The cloned latch's container load (screen, slot 0) becomes y (slot 1).
        loads = [i for i, r in enumerate(rows) if i < subs[-1] and i > subs[0]
                 and ((r['name'] == 'LOAD_FAST' and r['arg'] == 0) or (r['name'] == 'LOAD_FAST_LOAD_FAST' and r['arg'] >> 4 == 0))]
        row = rows[loads[-1]]
        row['arg'] = 1 if row['name'] == 'LOAD_FAST' else (1 << 4) | (row['arg'] & 15)
        return recode(code, rows)
    check('compound_while_other_latch', rebuild(seeds['compound_while'], 'trim', other_latch), refused='trim')

    # 9. Raise tails: arms ending in different terminals (return versus raise)
    # do not share one continuation.
    def mixed_terminal(code):
        rows = decode(code)
        raises = [i for i, r in enumerate(rows) if r['name'] == 'RAISE_VARARGS']
        rows[raises[0]]['name'] = 'RETURN_VALUE'
        rows[raises[0]]['arg'] = 0
        return recode(code, rows)
    check('raise_tail_mixed_terminal', rebuild(seeds['raise_tails'], 'unsupported', mixed_terminal), refused='unsupported',
          allow_verified=True)

    report = dict(interpreter=oracle.fingerprint(), counts=dict(counts), rows=rows)
    (args.work/'report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(tag, json.dumps(dict(counts), sort_keys=True))


if __name__ == '__main__':
    main()

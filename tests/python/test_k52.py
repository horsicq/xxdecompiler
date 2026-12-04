# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K52 protected-suite tests: compile, mutate, decompile and compare strictly.

The fixtures in k52/src are compiled with the running interpreter at
optimization levels 0-2, decompiled by the native driver and checked by the
strict comparator; the structured functions are pinned per release and the
level-0 output is compared with a snapshot. Hand mutations of the bytecode and
of the exception table break one precondition of a K52 proof each; the mutated
function must then be a fallback while every structured object still verifies.
Inputs and outputs are never imported or executed."""
import argparse, importlib.util, json, marshal, opcode, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import test_proof_gaps as bytecode

MINOR = sys.version_info[1]
TAILS = ['stop_pump', 'flush_ready', 'version_numbers', 'guarded_insert', 'recall_selection', 'route', 'cut_state',
         'lookup', 'describe', 'pick_number', 'checked', 'explicit_none', 'retry_all']
WITHS = ['save_text', 'count_up', 'write_quietly', 'close_all', 'reraise_all', 'read_or_false', 'listing', 'stamp']
# Code objects that must be structured and verified, per release tag.
REQUIRED = {
    'try_tails': {
        'py310': TAILS + ['explicit_after'],
        'py311': TAILS + ['pick_inside', 'explicit_after'],
        'py312': TAILS + ['pick_inside'],
        'py313': TAILS + ['pick_inside'],
    },
    'with_exits': {
        'py310': WITHS + ['nested_managers'], 'py311': WITHS + ['nested_managers'], 'py312': WITHS, 'py313': WITHS,
    },
    'finally_nested': {
        'py310': ['close_if_open', 'looped_step'],
        'py311': ['close_if_open', 'guarded_step', 'report_and_raise', 'looped_step'],
        'py312': ['guarded_step', 'report_and_raise', 'looped_step'],
        'py313': ['close_if_open', 'guarded_step', 'report_and_raise', 'looped_step'],
    },
}
# 3.12 and 3.13 keep a marker in front of an explicit `return None` behind the
# try; the exception recovery would drop that statement. A manager whose last
# statement is a try around another manager leaves a handler island behind
# the exit call. Both stay named fallbacks.
# 3.12 alone keeps a marker behind the branching arm of a finally's normal copy.
REFUSED = {
    'try_tails': {'py312': ['explicit_after'], 'py313': ['explicit_after']},
    'with_exits': {'py312': ['nested_managers'], 'py313': ['nested_managers']},
    'finally_nested': {'py312': ['close_if_open']},
}
UNCONDITIONAL = ('JUMP_FORWARD', 'JUMP_BACKWARD', 'JUMP_ABSOLUTE', 'JUMP_BACKWARD_NO_INTERRUPT')


def retarget(body, row, target):
    """Point one unconditional relative jump at another offset; the size must not change."""
    raw = bytearray(body.co_code)
    assert row['name'] in ('JUMP_FORWARD', 'JUMP_BACKWARD', 'JUMP_BACKWARD_NO_INTERRUPT') and row['arg'] < 256, row
    forward = target >= row['end']
    name = 'JUMP_FORWARD' if forward else 'JUMP_BACKWARD'
    if forward != (row['name'] == 'JUMP_FORWARD'):
        # Only releases where both spellings have the same size can turn a jump around.
        assert bytecode.caches(opcode.opmap[name]) == bytecode.caches(opcode.opmap[row['name']]), (row, target)
        raw[row['offset']] = opcode.opmap[name]
    arg = (target - row['end']) // 2 if forward else (row['end'] - target) // 2
    assert 0 <= arg < 256, (row, target)
    raw[row['offset'] + 1] = arg
    return body.replace(co_code=bytes(raw))


def handler_exit(ops):
    """The first handler's normal exit jump (behind its POP_EXCEPT)."""
    pop = next(r for r in ops if r['name'] == 'POP_EXCEPT')
    return next(r for r in ops if r['offset'] > pop['offset'] and r['name'] in UNCONDITIONAL)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--observe', action='store_true', help='report outcomes without the required/refused assertions')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows = []

    def run(name, code, opt=0, refuse=None):
        pyc = a.work/(name+'.pyc'); out = a.work/(name+'.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(out)], capture_output=True, timeout=60,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        compile(out.read_bytes(), name, 'exec', dont_inherit=True, optimize=opt)
        result = oracle.compare_paths(pyc, out, flags=code.co_flags & 0x1fe0000, unit=unit, optimize=opt)
        assert result['status'] in ('verified', 'incomplete'), (name, result)
        assert sum(o['status'] == 'verified' for o in result['code_objects']) == unit['structured'], (name, result, unit)
        assert not unit['failed'], (name, unit)
        outcome = {o['qualified_name']: o['outcome'] for o in unit['code_objects']}
        reason = {o['qualified_name']: o['reason'] for o in unit['code_objects']}
        if refuse and not a.observe:
            assert outcome[refuse] == 'fallback' and reason[refuse], (name, refuse, unit)
        row = dict(name=name, unit=unit, comparison=result); rows.append(row)
        (a.work/(name+'.json')).write_text(json.dumps(row, indent=2)+'\n')
        return out, unit, outcome

    controls = {}
    for source in sorted((HERE/'k52/src').glob('*.py')):
        controls[source.stem] = compile(source.read_bytes(), source.name, 'exec', dont_inherit=True, optimize=0)
        for opt in (0, 1, 2):
            code = compile(source.read_bytes(), source.name, 'exec', dont_inherit=True, optimize=opt)
            out, unit, outcome = run(source.stem+'_opt'+str(opt), code, opt)
            if not a.observe:
                for name in REQUIRED.get(source.stem, {}).get(tag, []):
                    assert outcome[name] == 'structured', (source.stem, opt, name, unit)
                for name in REFUSED.get(source.stem, {}).get(tag, []):
                    assert outcome[name] == 'fallback', (source.stem, opt, name, unit)
            if opt == 0:
                dest = HERE/'k52/expected'/tag/source.name
                if a.update_snapshots:
                    dest.parent.mkdir(parents=True, exist_ok=True); dest.write_bytes(out.read_bytes())
                elif not a.observe:
                    assert dest.read_bytes() == out.read_bytes(), (source, 'snapshot')

    def mutate(name, fixture, function, change):
        seen = []
        def guarded(body):
            seen.append(body.co_name)
            fresh = change(body)
            assert fresh.co_code != body.co_code or getattr(fresh, 'co_exceptiontable', b'') != getattr(body, 'co_exceptiontable', b''), name
            return fresh
        code = bytecode.rebuild(controls[fixture], function, guarded)
        assert seen == [function], (name, seen)
        run(name, code, refuse=function)

    if MINOR >= 11:
        def try_entry(body):
            """(entries, index of the try entry with the smallest start, rows)."""
            entries = bytecode.table_parse(body.co_exceptiontable)
            plain = [i for i, e in enumerate(entries) if not e[4]]
            return entries, min(plain, key=lambda i: entries[i][0]), bytecode.decode(body)

        # 1. py_k52_try_tail: the handler's exit enters the run behind the
        #    protected range (the arm's `return`) instead of the statement
        #    behind the try. Every stack depth agrees. Structured as the
        #    original source, `except: pass` would continue with the insert.
        def handler_enters_tail(body):
            entries, at, ops = try_entry(body)
            jump = handler_exit(ops)
            tail = [r for r in ops if entries[at][1] <= r['offset'] < entries[at][2]]
            ret = next(r for r in tail if r['name'] in ('RETURN_CONST', 'LOAD_CONST'))
            assert ret['offset'] != ops[jump['target']]['offset'], (ret, jump)
            return retarget(body, jump, ret['offset'])
        if MINOR != 13:  # 3.13: the two jump spellings differ in size
            mutate('tail_entered_by_handler', 'try_tails', 'guarded_insert', handler_enters_tail)

        # 2. py_k52_try_tail: the try's entry ends in front of the arm's last
        #    call: the run behind the protected range holds an effect.
        def uncover_tail_effect(body):
            entries, at, ops = try_entry(body)
            calls = [r for r in ops if entries[at][0] < r['offset'] < entries[at][1] and r['name'] in ('CALL', 'PRECALL')]
            assert len(calls) >= 2, calls
            entries[at][1] = [r for r in calls if r['name'] == calls[-1]['name']][-1]['offset']
            if calls[-1]['name'] == 'CALL' and any(r['name'] == 'PRECALL' for r in calls):
                entries[at][1] = [r for r in calls if r['name'] == 'PRECALL'][-1]['offset']
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        mutate('tail_with_effect', 'try_tails', 'guarded_insert', uncover_tail_effect)

        # 3. py_k52_try_tail: a foreign table entry (the handler's own unwind
        #    target) covers the arm's constant return in the run.
        def cover_tail(body):
            entries, at, ops = try_entry(body)
            unwind = next(e for e in entries if e[4] and e[0] <= entries[at][2] < e[1])
            tail = [r for r in ops if entries[at][1] <= r['offset'] < entries[at][2]]
            ret = next(r for r in tail if r['name'] in ('RETURN_CONST', 'RETURN_VALUE'))
            entries.insert(at + 1, [ret['offset'], ret['end'], unwind[2], unwind[3], 1])
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        mutate('tail_foreign_entry', 'try_tails', 'cut_state', cover_tail)

        # 4. py_k52_finally_resume: the finally no longer covers the unwind
        #    epilogue of the nested try, so that try does not unwind into it.
        def drop_unwind_cover(body):
            entries, ops = bytecode.table_parse(body.co_exceptiontable), bytecode.decode(body)
            by_offset = {r['offset']: r for r in ops}
            last = max(e[2] for e in entries if not e[4])  # the finally dispatch
            victims = [i for i, e in enumerate(entries) if not e[4] and e[2] == last and by_offset[e[0]]['name'] == 'COPY']
            assert len(victims) == 1, (entries, victims)
            del entries[victims[0]]
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        mutate('finally_without_nested_unwind', 'finally_nested', 'guarded_step', drop_unwind_cover)

        # 5. py_k52_finally_resume: the nested handler leaves for the cleanup
        #    copy and skips the protected statement behind the nested try.
        def handler_skips_statement(body):
            ops = bytecode.decode(body)
            jump = handler_exit(ops)
            old = ops[jump['target']]
            pop = next(r for r in ops if r['offset'] >= old['offset'] and r['name'] == 'POP_TOP')
            assert (jump['name'] == 'JUMP_FORWARD') == (pop['end'] > jump['end']), (jump, pop)
            return retarget(body, jump, pop['end'])
        mutate('finally_handler_skips_statement', 'finally_nested', 'guarded_step', handler_skips_statement)

    if MINOR >= 12:
        # 6. py_k52_with_nested_exit: the manager no longer covers the unwind
        #    epilogue of the try that ends its suite.
        def drop_manager_cover(body):
            entries, ops = bytecode.table_parse(body.co_exceptiontable), bytecode.decode(body)
            by_offset = {r['offset']: r for r in ops}
            manager = next(e[2] for e in sorted(entries) if e[4])  # the first entry is the manager's
            victims = [i for i, e in enumerate(entries) if e[4] and e[2] == manager and by_offset[e[0]]['name'] == 'COPY']
            assert len(victims) == 1, (entries, victims)
            del entries[victims[0]]
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        mutate('with_without_nested_unwind', 'with_exits', 'write_quietly', drop_manager_cover)

        # 7. py_k52_with_nested_exit: the try ends one instruction early, so
        #    its protected range no longer ends in front of the exit call.
        def shorten_try(body):
            entries, ops = bytecode.table_parse(body.co_exceptiontable), bytecode.decode(body)
            at = next(i for i, e in enumerate(entries) if not e[4])
            last = [r for r in ops if entries[at][0] <= r['offset'] < entries[at][1]][-1]
            assert last['name'] == 'POP_TOP', last
            entries[at][1] = last['offset']
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        mutate('with_try_ends_early', 'with_exits', 'write_quietly', shorten_try)

    (a.work/'summary.json').write_text(json.dumps(dict(release=tag, rows=rows), indent=2)+'\n')
    print(tag, [(r['name'], r['comparison']['status'], r['unit']['structured'], r['unit']['fallback']) for r in rows])


if __name__ == '__main__':
    main()

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K47 open-span tests: compile, mutate, decompile and compare strictly.

Fixtures are compiled with the running interpreter at optimization levels 0-2,
decompiled by the native driver and checked by the strict comparator. Hand
mutations of the bytecode and of the exception table must be refused for the
mutated code object. Inputs and outputs are never imported or executed."""
import argparse, importlib.util, json, marshal, opcode, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import test_proof_gaps as bytecode

# Code objects that must be structured and verified, per release tag. Every
# other object may be a named fallback; a structured object always verifies.
REQUIRED = {
    'plain_statements': {
        'py310': ['parse_width', 'step_until', 'drain', 'freeze', 'first_address', 'resolve', 'fill_missing', 'retry_tail'],
        'py311': ['parse_width', 'single_item', 'step_until', 'drain', 'freeze', 'first_address', 'resolve', 'fill_missing', 'retry_tail'],
        'py312': ['parse_width', 'drain', 'freeze', 'first_address', 'resolve', 'fill_missing', 'retry_tail'],
        'py313': ['parse_width', 'step_until', 'freeze', 'first_address', 'resolve', 'fill_missing', 'retry_tail'],
    },
    'shared_returns': {
        'py310': ['code_line', 'plain_tail', 'scan_lines', 'unregister', 'lookup_flag', 'lookup_state', 'lookup_after'],
        'py311': ['code_line', 'plain_tail', 'scan_lines', 'unregister', 'lookup_flag', 'lookup_state', 'lookup_after'],
        'py312': ['code_line', 'plain_tail', 'scan_lines', 'unregister', 'lookup_flag', 'lookup_state'],
        'py313': ['code_line', 'plain_tail', 'scan_lines', 'unregister', 'lookup_flag', 'lookup_state', 'lookup_after'],
    },
    'suite_statements': {
        'py310': ['quit_session', 'join_parts'],
        'py311': ['quit_session', 'take_slot', 'copy_lines', 'join_parts'],
        'py312': ['quit_session', 'take_slot', 'copy_lines', 'join_parts'],
        'py313': ['quit_session', 'take_slot', 'copy_lines', 'join_parts'],
    },
    'finally_copies': {
        'py310': ['swap_setting', 'swap_pair'], 'py311': ['swap_setting', 'swap_pair'],
        'py312': ['swap_setting', 'swap_pair'], 'py313': ['swap_setting', 'swap_pair'],
    },
    'clause_ends': {
        'py310': ['collect', 'collect_flat', 'first_signature', 'note_signatures'],
        'py311': ['collect_flat'],
        'py312': ['collect', 'collect_flat', 'note_signatures'],
        'py313': ['collect_flat'],
    },
}
# 3.13 keeps a clause-end latch that the flattened spelling cannot reproduce.
REFUSED = {'clause_ends': {'py313': ['collect', 'note_signatures']}}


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
        if refuse and not a.observe:
            assert outcome[refuse] == 'fallback', (name, refuse, unit)
        row = dict(name=name, unit=unit, comparison=result); rows.append(row)
        (a.work/(name+'.json')).write_text(json.dumps(row, indent=2)+'\n')
        return out, unit, outcome

    controls = {}
    for source in sorted((HERE/'open_spans/src').glob('*.py')):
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
                dest = HERE/'open_spans/expected'/tag/source.name
                if a.update_snapshots:
                    dest.parent.mkdir(parents=True, exist_ok=True); dest.write_bytes(out.read_bytes())
                elif not a.observe:
                    assert dest.read_bytes() == out.read_bytes(), (source, 'snapshot')

    def rows_of(body):
        return bytecode.decode(body)

    def retarget(body, row, target):
        """Point one jump at another instruction offset; sizes must not change."""
        raw = bytearray(body.co_code)
        size = row['end'] - row['offset']
        # The instruction following the jump and its inline caches is the base of a relative jump.
        if row['name'] in ('JUMP_BACKWARD', 'JUMP_BACKWARD_NO_INTERRUPT', 'POP_JUMP_BACKWARD_IF_FALSE', 'POP_JUMP_BACKWARD_IF_TRUE'):
            arg = (row['end'] - target) // 2
        elif row['name'] in ('JUMP_ABSOLUTE', 'POP_JUMP_IF_FALSE', 'POP_JUMP_IF_TRUE') and sys.version_info[:2] == (3, 10):
            arg = target // 2
        else:
            arg = (target - row['end']) // 2
        assert 0 <= arg < 256 and size >= 2, (row, target)
        at = row['offset']
        while raw[at] == opcode.opmap.get('EXTENDED_ARG', -1): raw[at+1] = 0; at += 2
        raw[at+1] = arg
        return body.replace(co_code=bytes(raw))

    # The handler's exit skips the test and the first statement of the
    # unprotected `if` behind the try: it enters that statement's suite. Every
    # stack depth agrees, so only the region proofs can refuse it.
    def enter_suite(body):
        ops = rows_of(body)
        pop = next(r for r in ops if r['name'] == 'POP_EXCEPT')
        match = next(r for r in ops if r['name'] in ('CHECK_EXC_MATCH', 'JUMP_IF_NOT_EXC_MATCH'))
        jump = next(r for r in ops if r['offset'] > pop['offset'] and r['name'] in ('JUMP_BACKWARD', 'JUMP_BACKWARD_NO_INTERRUPT', 'JUMP_FORWARD', 'JUMP_ABSOLUTE'))
        tests = [r for r in ops if r['name'].startswith('POP_JUMP') and not match['offset'] <= r['offset'] <= pop['offset']]
        suite = max(r['end'] for r in tests)  # first instruction of the `if` suite
        first = next(r for r in ops if r['offset'] > suite and r['name'] == 'POP_TOP')
        assert first['end'] != jump['offset'], (first, jump)
        return retarget(body, jump, first['end'])
    run('handler_enters_suite', bytecode.rebuild(controls['plain_statements'], 'retry_tail', enter_suite), refuse='retry_tail')

    if sys.version_info[:2] >= (3, 12):
        # The exceptional copy of the finally suite loads a different local
        # than the normal copy: the two copies are not one source suite.
        def other_local(body):
            ops = rows_of(body)
            load = next(r for r in ops if r['name'] == 'LOAD_FAST_CHECK')
            assert load['arg'] != 0 and load['end'] - load['offset'] == 2, load
            raw = bytearray(body.co_code); raw[load['offset']+1] = 0
            return body.replace(co_code=bytes(raw))
        run('finally_copy_other_local', bytecode.rebuild(controls['finally_copies'], 'swap_setting', other_local), refuse='swap_setting')

    modern = sys.version_info[:2] >= (3, 11)
    if modern:
        def first_entry(body):
            entries = bytecode.table_parse(body.co_exceptiontable)
            return entries, min(range(len(entries)), key=lambda i: entries[i][0])

        # 1. The try's entry also covers the tail of the unprotected `if` in
        #    front of it: that statement has no uniform transfer any more.
        def cover_statement(body):
            entries, at = first_entry(body)
            ops = rows_of(body)
            start = next(r for r in ops if r['offset'] >= 2 and r['name'] in ('LOAD_FAST', 'LOAD_GLOBAL', 'LOAD_ATTR', 'CALL', 'PRECALL')
                         and r['offset'] > next(x for x in ops if x['name'].startswith('POP_JUMP'))['offset'])
            assert start['offset'] < entries[at][0], (start, entries)
            entries[at][0] = start['offset']
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        run('covered_open_statement', bytecode.rebuild(controls['plain_statements'], 'parse_width', cover_statement), refuse='parse_width')

        # 2. The suite loses coverage of an effectful instruction: a table gap
        #    that is not one of the compiler's non-raising edges.
        def uncover_effect(body):
            entries, at = first_entry(body)
            ops = [r for r in rows_of(body) if entries[at][0] <= r['offset'] < entries[at][1]]
            call = next(r for r in ops if r['name'] in ('CALL', 'CALL_FUNCTION', 'CALL_METHOD') and r['offset'] > entries[at][0])
            first = list(entries[at]); second = list(entries[at])
            first[1] = call['offset']; second[0] = call['end']
            assert first[0] < first[1] and second[0] < second[1], (entries[at], call)
            entries[at:at+1] = [first, second]
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        run('uncovered_suite_effect', bytecode.rebuild(controls['suite_statements'], 'join_parts', uncover_effect), refuse='join_parts')

        # 3. One suite, two stack depths.
        def split_depth(body):
            entries, at = first_entry(body)
            ops = [r for r in rows_of(body) if entries[at][0] <= r['offset'] < entries[at][1]]
            middle = ops[len(ops)//2]
            first = list(entries[at]); second = list(entries[at])
            first[1] = middle['offset']; second[0] = middle['offset']; second[3] += 1
            assert first[0] < first[1] and second[0] < second[1]
            entries[at:at+1] = [first, second]
            return body.replace(co_exceptiontable=bytecode.table_build(entries))
        run('suite_depth_split', bytecode.rebuild(controls['suite_statements'], 'join_parts', split_depth), refuse='join_parts')

        # 4. The handler's exit enters the body of an unprotected `if` behind
        #    the try instead of joining at a statement boundary.
        def enter_statement(body):
            ops = rows_of(body)
            pop = [r for r in ops if r['name'] == 'POP_EXCEPT'][0]
            jump = next(r for r in ops if r['offset'] > pop['offset'] and r['name'] in ('JUMP_BACKWARD', 'JUMP_FORWARD'))
            header = next(r for r in ops if r['name'] == 'FOR_ITER')
            tests = [r for r in ops if r['name'].startswith('POP_JUMP') and header['offset'] < r['offset'] < pop['offset']]
            inside = tests[-1]['end']  # first instruction of the last `if` body of the loop
            assert jump['name'] == 'JUMP_BACKWARD' and inside < jump['offset'], (jump, inside)
            return retarget(body, jump, inside)
        run('handler_enters_statement', bytecode.rebuild(controls['plain_statements'], 'freeze', enter_statement), refuse='freeze')
    else:
        # 3.10: the handler's `continue` enters the body of a later unprotected `if`.
        def enter_statement(body):
            ops = rows_of(body)
            pop = [r for r in ops if r['name'] == 'POP_EXCEPT'][0]
            jump = next(r for r in ops if r['offset'] > pop['offset'] and r['name'] == 'JUMP_ABSOLUTE')
            tests = [r for r in ops if r['name'].startswith('POP_JUMP') and r['offset'] > jump['offset']]
            return retarget(body, jump, tests[-1]['end'])
        run('handler_enters_statement', bytecode.rebuild(controls['plain_statements'], 'freeze', enter_statement), refuse='freeze')
    (a.work/'summary.json').write_text(json.dumps(dict(release=tag, rows=rows), indent=2)+'\n')
    print(tag, [(r['name'], r['comparison']['status'], r['unit']['structured'], r['unit']['fallback']) for r in rows])


if __name__ == '__main__':
    main()

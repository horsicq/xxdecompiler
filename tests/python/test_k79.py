# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K79: 3.10-3.13 try/except inside for and while loops (compile only).

Controls: every structured code object of the fixtures compares equal with the
strict comparator, the named functions are recovered on the releases K79 admits
them, and the driver output equals the per-release snapshot.
Refusals: hand-built inputs that differ from a recovered control in one checked
fact must be refused with a reason.
Edits: every single-fact edit of every fixture function (k79/edits79.py: K76's
edits plus jump respellings and operand bits; k66/blockedit.py on 3.10) is either refused or compares equal, except the
pinned edits the I11b base accepts as well. Nothing is imported or executed.
"""
import argparse, hashlib, json, opcode, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'k76'))
import compare_code as oracle
import test_proof_gaps as H
import edits as E
sys.path.insert(0, str(HERE / 'k79'))
import edits79

MINOR = sys.version_info[1]
TAG = 'py%d%d' % sys.version_info[:2]
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)

# Functions that must be recovered and compare equal, by fixture and release.
NEW = (12, 13)
RECOVERED = {
    'none_while': {m: ('clear_frames', 'last_live', 'drain') for m in NEW},
    'forever_try': {m: ('accept_all', 'pop_live', 'read_number', 'scan_array', 'skip_blank', 'scan_quoted') for m in NEW},
    'for_break': {m: ('first_readable', 'connect_any', 'probe') for m in NEW},
    'try_return': {m: ('owner_of', 'first_number', 'find_entry', 'lookup_any') for m in NEW},
    'else_latch': {11: ('copy_attributes', 'enable_all', 'count_hidden', 'read_setting')},
    'cleanups': {11: ('ternary_chain',), 12: ('with_and_none', 'forever_handler_for', 'none_handler_for', 'scan_elif'),
                 13: ('with_and_none', 'forever_handler_for', 'none_handler_for', 'scan_elif')},
    'decisions': {11: ('collect_known', 'pick_default', 'read_then_scan'), 12: ('route_pairs', 'filter_members', 'drain_checked', 'skip_pairs', 'drain_then_report'),
                  13: ('route_pairs', 'filter_members', 'drain_checked', 'skip_pairs', 'drain_then_report')},
}
# Accepted mismatching edits that the I11b base accepts too (the base refuses or accepts the same
# edited input through paths K79 does not touch). The sweep must find exactly these.
# Round 2: the fixtures `decisions` put if/else statements and boolean chains beside the loops; the
# base accepts single-jump edits of those in every function it recovers itself (3.10 all of them,
# 3.11 the `while` forms, 3.12/3.13 the for/try/else forms). They are pinned here as base holes; the
# same edits are refused in the functions only K79 recovers (hand-built cases `decision_*`).
# I13: R9 (merged) refuses some of these base holes; the pins it closed were removed
# (3.10 filter_members x2, 3.11 sixteen edits; see reports/I13.md). No pin was added.
KNOWN_OPEN = {
    10: {('collect_known', ('block', 'jump', 1, 8)), ('collect_known', ('block', 'jump', 3, 13)), ('collect_known', ('block', 'jump', 8, 38)), ('collect_known', ('jump', 1, 8)), ('collect_known', ('jump', 3, 13)), ('collect_known', ('jump', 8, 38)), ('drain_checked', ('block', 'jump', 3, 12)), ('drain_checked', ('block', 'jump', 7, 21)), ('drain_checked', ('jump', 3, 12)), ('drain_checked', ('jump', 7, 21)), ('drain_then_report', ('block', 'jump', 35, 44)), ('drain_then_report', ('block', 'jump', 35, 46)), ('drain_then_report', ('jump', 35, 44)), ('drain_then_report', ('jump', 35, 46)), ('pick_default', ('block', 'jump', 1, 3)), ('pick_default', ('jump', 1, 3)), ('route_pairs', ('block', 'jump', 1, 8)), ('route_pairs', ('block', 'jump', 3, 13)), ('route_pairs', ('jump', 1, 8)), ('route_pairs', ('jump', 3, 13)), ('with_and_none', ('block', 'jump', 59, 68)), ('with_and_none', ('block', 'jump', 59, 70)), ('with_and_none', ('jump', 59, 68)), ('with_and_none', ('jump', 59, 70))},
    # K85: the 3.10 pins count_hidden (jump 16 -> 5, plain and block) are closed (refused) and were removed.
    # F1: the 3.11 pin (check_classes, jump 30 -> 42) is closed and was removed. No pin was added.
    11: {('clear_frames', ('jump', 17, 29)), ('drain', ('const', 40, 0)), ('drain', ('const', 40, 1)), ('drain_checked', ('jump', 4, 13)), ('drain_checked', ('jump', 6, 24)), ('drain_checked', ('jump', 39, 51)), ('none_handler_for', ('jump', 27, 39)), ('route_pairs', ('jump', 2, 11)), ('route_pairs', ('jump', 4, 18)), ('scan_quoted', ('const', 17, 3)), ('scan_quoted', ('const', 17, 4))},
    # F1: nine 3.12 pins are closed and were removed (a jump retargeted to the loop latch: check_classes,
    # collect_known, copy_attributes, count_hidden, enable_all, pick_default, read_setting, read_then_scan,
    # ternary_chain). No pin was added.
    # K97: the 3.12/3.13 pins forever_handler_for (exc_end 0 +1: the entry then covers the loop's jump back to the
    # header) are closed by py_k97_covered_exit and were removed. No pin was added.
    12: {('collect_known', ('jump', 2, 10)), ('collect_known', ('jump', 4, 10)), ('collect_known', ('jump', 10, 32)), ('connect_any', ('exc_end', 0, 1))},
    # K85: the 3.13 pin collect_known (jump 12 -> 35, a jump to a bare return None block) is closed (refused, rule R) and was removed.
    13: {('collect_known', ('jump', 3, 12)), ('collect_known', ('jump', 6, 18)), ('connect_any', ('exc_end', 0, 1)), ('forever_handler_for', ('jump', 26, 7))},
}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--skip-edits', action='store_true')
    p.add_argument('--list-open', action='store_true', help='print the accepted mismatching edits instead of asserting them')
    a = p.parse_args()
    assert sys.version_info[0] == 3 and 10 <= MINOR <= 13, 'releases 3.10-3.13 only'
    work = a.work
    work.mkdir(parents=True, exist_ok=True)
    driver = a.driver.resolve()
    rows = []

    def decompile(name, code):
        pyc, source, unitfile = work / (name + '.pyc'), work / (name + '.py'), work / (name + '.unit.json')
        H.write_pyc(pyc, code)
        unit = H.run(driver, pyc, source)
        unitfile.write_text(json.dumps(unit, indent=2) + '\n')
        cmd = [sys.executable, '-I', '-B', str(HERE / 'compare_code.py'), '--original', str(pyc), '--source', str(source),
               '--unit-report', str(unitfile), '--flags', hex(code.co_flags & 0x1fe0000), '--json']
        compared = subprocess.run(cmd, capture_output=True, timeout=120, creationflags=NO_WINDOW)
        result = json.loads(compared.stdout)
        compile(source.read_bytes(), name, 'exec', dont_inherit=True, optimize=0)
        assert result['status'] != 'does_not_compile', (name, result)
        verified = sum(o['status'] == 'verified' for o in result['code_objects'])
        assert unit['structured'] == verified, (name, 'structured output does not compare equal', result)
        return unit, result, source

    def outcome(unit, target):
        found = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == target]
        assert found, (target, 'missing')
        return found

    def refused(name, code, target):
        unit, result, _ = decompile(name, code)
        found = outcome(unit, target)
        assert all(o['outcome'] != 'structured' and o['reason'] for o in found), (name, target, found)
        rows.append(dict(case=name, target=target, refused=True, reason=found[0]['reason']))
        print(TAG, name, 'refused:', found[0]['reason'], flush=True)

    fixtures = {}
    for path in sorted((HERE / 'k79/fixtures').glob('*.py')):
        code = compile(path.read_bytes(), 'k79/' + path.name, 'exec', dont_inherit=True, optimize=0)
        fixtures[path.stem] = code
        unit, result, source = decompile(path.stem, code)
        for target in RECOVERED.get(path.stem, {}).get(MINOR, ()):
            assert all(o['outcome'] == 'structured' for o in outcome(unit, target)), (path.stem, target, outcome(unit, target))
        snapshot = HERE / 'k79/expected' / TAG / path.name
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(source.read_bytes())
        assert snapshot.read_bytes() == source.read_bytes(), (path.stem, 'snapshot differs')
        rows.append(dict(case=path.stem, structured=unit['structured'], fallback=unit['fallback'], status=result['status'],
                         sha256=hashlib.sha256(source.read_bytes()).hexdigest()))
        print(TAG, path.stem, result['status'], unit['structured'], unit['fallback'], flush=True)

    def edited(case, stem, name, pick):
        """pick(rows, code) returns edits (edits.py tuples) or code changers; each must be refused."""
        fixture = fixtures[stem]
        base = [c for c in H.tree(fixture) if c.co_name == name][0]
        count = 0
        for m in pick(H.decode(base), base):
            change = m if callable(m) else (lambda f, m=m: edits79.apply(f, m))
            if change(base) is None:
                continue
            count += 1
            refused('%s_%d' % (case, count), H.rebuild(fixture, name, change), name)
        assert count, (case, 'no applicable edit')

    def index(rows_, test, nth=0):
        return [i for i, r in enumerate(rows_) if test(i, r)][nth]

    def handler_exit(rows_, nth=0):
        """The unconditional jump that ends handler nth (directly behind its POP_EXCEPT)."""
        return index(rows_, lambda i, r: i and rows_[i - 1]['name'] == 'POP_EXCEPT' and r['target'] is not None
                     and not r['name'].startswith('POP_JUMP'), nth)

    def respell(position, name):
        """One fact: the raw opcode of one argument-compatible instruction."""
        def change(f):
            row = H.decode(f)[position]
            raw = bytearray(f.co_code)
            at = row['end'] - 2 - 2 * H.caches(opcode.opmap[row['name']])
            assert raw[at] == opcode.opmap[row['name']]
            raw[at] = opcode.opmap[name]
            return f.replace(co_code=bytes(raw))
        return change

    def entry(change):
        """One fact of the first exception-table entry (start, end, target, depth, lasti)."""
        def apply(f):
            entries = H.table_parse(f.co_exceptiontable)
            change(min(entries, key=lambda e: e[0]))
            return f.replace(co_exceptiontable=H.table_build(sorted(entries)))
        return apply

    if MINOR in NEW:
        # ---- while x is not None: around a try (py_k79_none_origin, py_k79_cloned_exits) ----
        # The handler's fall-through jump retargeted to the cloned `return None` of the entry test:
        # every such copy has exactly one conditional predecessor.
        edited('none_while_exit_copy', 'none_while', 'clear_frames',
               lambda rows_, f: [('jump', handler_exit(rows_), index(rows_, lambda i, r: r['name'] == 'RETURN_CONST', -1))])
        # The handler's continue retargeted to the short exit behind the loop: a source break is the
        # inlined copy of that exit, never a jump to it.
        edited('none_while_break_jump', 'none_while', 'last_live',
               lambda rows_, f: [('jump', handler_exit(rows_),
                                  index(rows_, lambda i, r: i > 1 and rows_[i - 1]['name'] == 'JUMP_BACKWARD'
                                        and rows_[i - 2]['name'].startswith('POP_JUMP')))])
        # The cloned latch test loads another local than the entry test.
        def other_local(f):
            rows_ = H.decode(f)
            latch = index(rows_, lambda i, r: r['name'] == 'JUMP_BACKWARD' and i > 1 and rows_[i - 1]['name'].startswith('POP_JUMP_IF_N'))
            load = rows_[latch - 2]
            assert load['name'] == 'LOAD_FAST'
            raw = bytearray(f.co_code)
            raw[load['offset'] + 1] ^= 1
            return f.replace(co_code=bytes(raw))
        edited('none_while_latch_operand', 'none_while', 'last_live', lambda rows_, f: [other_local])

        # ---- while True: try with the handler block directly behind the latch (py_k79_forever_try) ----
        # The handler's continue with the uninterruptible spelling.
        # (3.13 gives JUMP_BACKWARD a cache entry: the same-size input is a NOP and the uninterruptible jump.)
        kind = (lambda at: ('respell', at, 'nop_first')) if MINOR >= 13 else (lambda at: respell(at, 'JUMP_BACKWARD_NO_INTERRUPT'))
        edited('forever_handler_kind', 'forever_try', 'accept_all', lambda rows_, f: [kind(handler_exit(rows_))])
        # The latch with the uninterruptible spelling.
        edited('forever_latch_kind', 'forever_try', 'accept_all',
               lambda rows_, f: [kind(index(rows_, lambda i, r: r['name'] == 'JUMP_BACKWARD'))])
        # The handler's continue retargeted into the loop body.
        edited('forever_handler_target', 'forever_try', 'accept_all',
               lambda rows_, f: [('jump', handler_exit(rows_), t) for t in range(3, index(rows_, lambda i, r: r['name'] == 'PUSH_EXC_INFO') - 1)])
        # An ordinary jump into the handler block.
        edited('forever_jump_into_handlers', 'forever_try', 'pop_live',
               lambda rows_, f: [('jump', index(rows_, lambda i, r: r['name'].startswith('POP_JUMP_IF_N')),
                                  index(rows_, lambda i, r: r['name'] == 'PUSH_EXC_INFO') + 1)])
        # The depth of the protected entry.
        edited('forever_entry_depth', 'forever_try', 'accept_all', lambda rows_, f: [entry(lambda e: e.__setitem__(3, e[3] + 1))])
        # The protected entry also covers the statement behind the try.
        edited('forever_entry_end', 'forever_try', 'accept_all', lambda rows_, f: [('exc_end', 0, 1)])

        # ---- for: try: ...; break / except: pass (py_k79_for_break) ----
        # The entry also covers the iterator pop of the break.
        edited('for_break_entry_end', 'for_break', 'first_readable', lambda rows_, f: [('exc_end', 0, 1)])
        # The break jump retargeted onto the END_FOR, or one instruction behind the loop exit.
        edited('for_break_target', 'for_break', 'first_readable',
               lambda rows_, f: [('jump', index(rows_, lambda i, r: r['name'] == 'JUMP_FORWARD'), t)
                                 for t in (index(rows_, lambda i, r: r['name'] == 'END_FOR'),
                                           rows_[index(rows_, lambda i, r: r['name'] == 'JUMP_FORWARD')]['target'] + 1)])

        # ---- for: try: return value / except: pass (py_k79_try_return) ----
        # The entry also covers the SWAP that drops the iterator.
        edited('try_return_entry_end', 'try_return', 'first_number', lambda rows_, f: [('exc_end', 0, 1)])
        # The entry ends one instruction early: the value is computed outside the protected range.
        edited('try_return_entry_short', 'try_return', 'first_number', lambda rows_, f: [('exc_end', 0, -1)])
        # The operand of the SWAP.
        def swap_three(f):
            rows_ = H.decode(f)
            swap = index(rows_, lambda i, r: r['name'] == 'SWAP')
            raw = bytearray(f.co_code)
            raw[rows_[swap]['offset'] + 1] = 3
            return f.replace(co_code=bytes(raw))
        edited('try_return_swap_operand', 'try_return', 'first_number', lambda rows_, f: [swap_three])

        # An unconditional jump from outside the try (the end of the if arm in front of it) retargeted
        # onto the jump behind the return triple: that jump is the statement's line-less exit jump and
        # the compiler threads every unconditional jump through it (round 2, review finding 3).
        edited('try_return_outside_jump', 'try_return', 'lookup_any',
               lambda rows_, f: [('jump', index(rows_, lambda i, r: r['name'] == 'JUMP_FORWARD'),
                                  index(rows_, lambda i, r: r['name'] == 'RETURN_VALUE') + 1)])

        # ---- decision shapes beside the admitted loop (round 2, review finding 7) ----
        conds = lambda rows_: [i for i, r in enumerate(rows_) if r['name'].startswith('POP_JUMP_IF')]
        arm_end = lambda rows_: index(rows_, lambda i, r: r['name'] == 'JUMP_FORWARD')
        # `if a and b: X else: Y`: the false edge of the first term retargeted onto the jump that ends
        # the if arm. The reducers print `if a: (if b: X else: Y)`, which compiles to other jumps.
        edited('decision_chain_to_arm_end', 'decisions', 'route_pairs', lambda rows_, f: [('jump', conds(rows_)[0], arm_end(rows_))])
        # The false edge of the second term leaves the statement instead of entering the else arm
        # (3.12: through the arm-end jump; 3.13: directly). Printed as `if a: (if b: X) else: Y`.
        edited('decision_second_term_exit', 'decisions', 'route_pairs',
               lambda rows_, f: [('jump', conds(rows_)[1], arm_end(rows_) if MINOR == 12 else rows_[arm_end(rows_)]['target'])])
        # `if k in t and r:`: the false edge of the membership test retargeted to the body. Printed
        # as `not k in t or r`, which the compiler folds into `k not in t or r`.
        edited('decision_negated_membership', 'decisions', 'filter_members', lambda rows_, f: [('jump', conds(rows_)[0], conds(rows_)[1] + 1)])
        # The jump that ends the if arm retargeted to the next instruction (the else arm).
        edited('decision_jump_to_next', 'decisions', 'route_pairs', lambda rows_, f: [('jump', arm_end(rows_), arm_end(rows_) + 1)])

        # The jump that ends the inner if arm retargeted onto the implicit `return None` behind the
        # statement: the compiler copies a short frame exit into every unconditional jump of ordinary
        # code that would target it.
        edited('decision_arm_end_to_exit', 'decisions', 'drain_then_report',
               lambda rows_, f: [('jump', index(rows_, lambda i, r: r['name'] == 'JUMP_FORWARD'),
                                  index(rows_, lambda i, r: r['name'] == 'RETURN_CONST'))])
        if MINOR == 12:
            # `for: if a and b: continue; S`: the false edge of the first term retargeted onto the
            # line-less latch of the for statement. 3.12 threads such an edge to the loop header.
            edited('decision_term_to_for_latch', 'decisions', 'skip_pairs',
                   lambda rows_, f: [('jump', conds(rows_)[0], index(rows_, lambda i, r: r['name'] == 'END_FOR') - 1)])

        # ---- round 3: a `with` in the same code object no longer switches rules off ----
        # The arm-end jump behind the loop retargeted onto the implicit `return None`.
        def arm_to_exit(rows_, f):
            jump = [i for i, r in enumerate(rows_) if r['name'] == 'JUMP_FORWARD' and i < index(rows_, lambda i, r: r['name'] == 'PUSH_EXC_INFO')][-1]
            return [('jump', jump, [i for i, r in enumerate(rows_) if r['name'] == 'RETURN_CONST' and i > jump][0])]
        edited('cleanup_arm_end_to_exit', 'cleanups', 'with_and_none', arm_to_exit)

        # ---- final layout proof of marked code objects (py_k79_final) ----
        # A constant operand changed so that one slot is no longer referenced by any instruction.
        edited('unreferenced_constant', 'forever_try', 'pop_live',
               lambda rows_, f: [('const', index(rows_, lambda i, r: r['name'] == 'LOAD_CONST' and isinstance(f.co_consts[r['arg']], str)), 0)])
    if MINOR == 13:
        # The boolean-conversion bit of a comparison that feeds a conditional jump cleared.
        def compare_bit(f):
            rows_ = H.decode(f)
            compare = index(rows_, lambda i, r: r['name'] == 'COMPARE_OP' and r['arg'] & 16)
            raw = bytearray(f.co_code)
            at = rows_[compare]['end'] - 2 - 2 * H.caches(opcode.opmap['COMPARE_OP'])
            assert raw[at] == opcode.opmap['COMPARE_OP']
            raw[at + 1] ^= 16
            return f.replace(co_code=bytes(raw))
        edited('compare_boolean_bit', 'forever_try', 'scan_array', lambda rows_, f: [compare_bit])
        # The handler's fall-through retargeted to the latch: the statements behind the try become an
        # else suite that ends with a leaving branch, and 3.13 keeps a marker at that join.
        # A source `continue` in the loop body with the uninterruptible spelling: once as the
        # single-fact input (code assembled again, tables moved) and once padded with a NOP to the
        # old size. 3.13 spells only handler exits that way (round 2, review finding 1).
        edited('continue_spelling', 'forever_try', 'scan_quoted',
               lambda rows_, f: [('respell', index(rows_, lambda i, r: r['name'] == 'JUMP_BACKWARD'), how)
                                 for how in ('resized', 'nop_first')])
        # Round 3, all as the single-fact resized input: a `continue` in a code object that also has
        # a `with`; the fall-through exit of the `with` cleanup and of a handler spelled interruptible;
        # the latch of a `for` inside a handler spelled uninterruptible.
        behind = lambda rows_, name, prev: index(rows_, lambda i, r: r['name'] == name and i and rows_[i - 1]['name'] == prev)
        edited('cleanup_continue_spelling', 'cleanups', 'with_and_none',
               lambda rows_, f: [('respell', index(rows_, lambda i, r: r['name'] == 'JUMP_BACKWARD'), 'resized')])
        edited('cleanup_with_exit_spelling', 'cleanups', 'with_and_none',
               lambda rows_, f: [('respell', behind(rows_, 'JUMP_BACKWARD_NO_INTERRUPT', 'POP_TOP'), 'resized')])
        edited('handler_exit_spelling', 'cleanups', 'none_handler_for',
               lambda rows_, f: [('respell', behind(rows_, 'JUMP_BACKWARD_NO_INTERRUPT', 'POP_EXCEPT'), 'resized')])
        edited('handler_latch_spelling', 'cleanups', 'forever_handler_for',
               lambda rows_, f: [('respell', index(rows_, lambda i, r: r['name'] == 'END_FOR') - 1, 'resized')])
        # The fall-through of the second handler retargeted to the loop latch: the if/elif behind the
        # try becomes an else suite that ends with a leaving elif chain and has no marker.
        edited('else_elif_without_marker', 'cleanups', 'scan_elif',
               lambda rows_, f: [('jump', handler_exit(rows_, -1), index(rows_, lambda i, r: r['name'] == 'PUSH_EXC_INFO') - 1)])
        edited('else_without_marker', 'forever_try', 'scan_array',
               lambda rows_, f: [('jump', handler_exit(rows_, -1), index(rows_, lambda i, r: r['name'] == 'PUSH_EXC_INFO') - 1)])
    if MINOR == 11:
        # ---- 3.11 try/except/else last in a loop body (py_k79_else_latch) ----
        # The threaded latch with the uninterruptible spelling.
        edited('else_latch_kind', 'else_latch', 'copy_attributes',
               lambda rows_, f: [respell(index(rows_, lambda i, r: r['name'] == 'PUSH_EXC_INFO') - 1, 'JUMP_BACKWARD_NO_INTERRUPT')])
        # The entry also covers the first instruction of the else suite.
        edited('else_latch_entry_end', 'else_latch', 'copy_attributes', lambda rows_, f: [('exc_end', 0, 1)])
        # The depth of the protected entry.
        edited('else_latch_entry_depth', 'else_latch', 'copy_attributes', lambda rows_, f: [entry(lambda e: e.__setitem__(3, e[3] + 1))])
        # The store in the protected suite goes to another local: `value` is then loaded without any
        # store, and the single NOP of the function is the try marker, not the remnant of a dead block.
        def unstored(f):
            rows_ = H.decode(f)
            store = index(rows_, lambda i, r: r['name'] == 'STORE_FAST' and f.co_varnames[r['arg']] == 'value')
            raw = bytearray(f.co_code)
            raw[rows_[store]['offset'] + 1] = 0
            return f.replace(co_code=bytes(raw))
        edited('else_latch_unstored_local', 'else_latch', 'copy_attributes', lambda rows_, f: [unstored])
        # The exit of the first handler (a plain try/except/else in front of the loop) retargeted to the
        # start of its else suite: an inline 3.11 handler never jumps back into its own try statement.
        def into_else(rows_, f):
            first = min(H.table_parse(f.co_exceptiontable), key=lambda e: e[0])
            return [('jump', handler_exit(rows_), index(rows_, lambda i, r: r['offset'] == first[1]))]
        edited('else_latch_handler_into_try', 'else_latch', 'read_setting', into_else)
        # The untaken branch of an `if` that ends an earlier `for` body retargeted from the line-less
        # latch to the loop header: 3.11 threads a conditional jump only through a jump with its line.
        edited('else_latch_conditional_to_header', 'else_latch', 'count_hidden',
               lambda rows_, f: [('jump', index(rows_, lambda i, r: r['name'].startswith('POP_JUMP_FORWARD_IF')),
                                  index(rows_, lambda i, r: r['name'] == 'FOR_ITER'))])

    if MINOR == 11:
        # ---- decision shapes beside the admitted loop (round 2, review finding 7) ----
        conds = lambda rows_: [i for i, r in enumerate(rows_) if r['name'].startswith('POP_JUMP_FORWARD_IF')]
        arm_end = lambda rows_: index(rows_, lambda i, r: r['name'] == 'JUMP_FORWARD')
        edited('decision_chain_to_arm_end', 'decisions', 'collect_known', lambda rows_, f: [('jump', conds(rows_)[0], arm_end(rows_))])
        # 3.11 does not thread a conditional jump through the line-less arm-end jump: the edited
        # false edge of the second term leaves the statement directly.
        edited('decision_second_term_exit', 'decisions', 'collect_known',
               lambda rows_, f: [('jump', conds(rows_)[1], rows_[arm_end(rows_)]['target'])])
        edited('decision_jump_to_next', 'decisions', 'collect_known', lambda rows_, f: [('jump', arm_end(rows_), arm_end(rows_) + 1)])
        # `x = a or b or c`: the first jump retargeted onto the second. Printed as `(a or b) or c`,
        # which 3.11 threads back into the flat chain.
        ors = lambda rows_: [i for i, r in enumerate(rows_) if r['name'] == 'JUMP_IF_TRUE_OR_POP']
        edited('decision_left_nested_value', 'decisions', 'pick_default', lambda rows_, f: [('jump', ors(rows_)[0], ors(rows_)[1])])
        # The false edge of an `if` in front of an inline try statement retargeted onto the exit jump
        # of that statement: 3.11 enters a try statement at its first instruction only.
        edited('try_entered_from_outside', 'decisions', 'read_then_scan',
               lambda rows_, f: [('jump', conds(rows_)[0], index(rows_, lambda i, r: r['name'] == 'PUSH_EXC_INFO') - 1)])

    edits = dict(skipped=True)
    if not a.skip_edits:
        totals, accepted = {}, set()
        for seed in sorted((HERE / 'k79/fixtures').glob('*.py')):
            for name, text in E.functions(seed):
                base = [c for c in E.tree(H.module(text)) if c.co_name == name][0]
                muts = [('none',)] + edits79.mutations(base)
                # Batches are split while a copy reports the whole-input work limit.
                for result in [edits79.sweep(driver, work, 'edit_%s' % name, name, text, muts)]:
                    for r in result:
                        totals[r['status']] = totals.get(r['status'], 0) + 1
                        assert r['status'] != 'driver_failed', (name, r)
                        if r['status'] == 'MISMATCH':
                            accepted.add((name, tuple(r['m'])))
                print(TAG, 'edits', name, len(muts), totals, flush=True)
        if MINOR == 10:
            # The 3.10 block stack: K66's generator over the same fixtures.
            sys.path.insert(0, str(HERE / 'k66'))
            import blockedit as B
            for seed in sorted((HERE / 'k79/fixtures').glob('*.py')):
                for name, text in B.functions(seed):
                    base = [c for c in B.tree(B.module(text, '<seed>')) if c.co_name == name][0]
                    muts = [('none',)] + B.mutations(base)
                    for at in range(0, len(muts), 150):
                        result, _ = B.run_batch(driver, work, 'block_%s_%d' % (name, at), name, text, muts[at:at + 150])
                        for r in result:
                            totals['block ' + r['status']] = totals.get('block ' + r['status'], 0) + 1
                            assert r['status'] != 'driver_failed', (name, r)
                            if r['status'] == 'MISMATCH':
                                accepted.add((name, ('block',) + tuple(r['m'])))
        if a.list_open:
            print(TAG, 'accepted', sorted(accepted))
        else:
            assert accepted == KNOWN_OPEN.get(MINOR, set()), ('accepted mismatching edits differ from the known open set',
                                                              sorted(accepted ^ KNOWN_OPEN.get(MINOR, set())))
        edits = totals
    (work / 'summary.json').write_text(json.dumps(dict(release=TAG, rows=rows, edits=edits), indent=2) + '\n')
    print(TAG, 'K79 cases', len(rows), 'edits', edits, flush=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

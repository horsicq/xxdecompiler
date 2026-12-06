# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K76: 3.10-3.13 decisions and handler layout in protected code (compile only).

Controls: every structured code object of the fixtures compares equal with the
strict comparator, and the driver output equals the per-release snapshot.
Refusals: compiler-made counterparts and hand-built inputs that differ from a
recovered control in one checked fact must be refused with a reason.
Edits: every single-fact edit of the selected functions is either refused or
compares equal (k76/edits.py). Nothing is imported or executed.
"""
import argparse, hashlib, json, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'k76'))
import compare_code as oracle
import test_proof_gaps as H
import edits as E
from edits import line_table, unit_lines

MINOR = sys.version_info[1]
TAG = 'py%d%d' % sys.version_info[:2]
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)

# Functions that must be refused in each release, by fixture.
REFUSED = {
    'refused_layout': {12: ('else_comprehension', '__call__'), 13: ('else_comprehension',)},
}
# Functions that must be recovered and compare equal in each release.
RECOVERED = {
    'loop_exits': {10: ('scan', 'poll'), 11: ('scan', 'poll'), 12: ('scan', 'poll'), 13: ('scan', 'poll')},
    'hole_closure': {10: ('loop_after_try', 'nested_forever'), 11: ('loop_after_try', 'nested_forever'),
                     12: ('loop_after_try', 'nested_forever'), 13: ('loop_after_try', 'nested_forever')},
}
# Every function of these fixtures is swept with every single-fact edit.
EDITED = ('handler_layout', 'hole_closure', 'loop_exits')
# Accepted mismatching edits that the I10 base accepts too and K76 leaves open (see reports/K76.md).
# The sweep must find exactly these: a new one fails the test, and so does a closed one still listed.
KNOWN_OPEN = {
    11: {('pages_else', ('jump', 46, 27)), ('pages_else', ('jump', 46, 32))},
    14: {('loop_after_try', ('jump', 22, 11)), ('loop_in_handler', ('jump', 39, 19)), ('loop_in_handler', ('exc_end', 2, 1)),
         ('nested_forever', ('jump', 20, 9)), ('nested_forever', ('jump', 25, 2)), ('scan', ('jump', 57, 6)),
         ('poll', ('jump', 28, 4))},
}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--skip-edits', action='store_true')
    a = p.parse_args()
    assert sys.version_info[0] == 3 and 10 <= MINOR <= 14, 'releases 3.10-3.14 only'
    work = a.work
    work.mkdir(parents=True, exist_ok=True)
    driver = a.driver.resolve()
    rows = []

    def decompile(name, code, original=None):
        pyc, source, unitfile = work / (name + '.pyc'), work / (name + '.py'), work / (name + '.unit.json')
        if MINOR >= 14 and original is not None:
            from test_k68 import preserved_payload
            pyc.write_bytes(preserved_payload(code, original))  # CodeType.replace drops 3.14 parameter bits
        else:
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

    def refused(name, code, target, original=None):
        unit, result, _ = decompile(name, code, original)
        found = outcome(unit, target)
        assert all(o['outcome'] != 'structured' and o['reason'] for o in found), (name, target, found)
        rows.append(dict(case=name, target=target, refused=True, reason=found[0]['reason']))
        print(TAG, name, 'refused:', found[0]['reason'], flush=True)

    fixtures = {}
    for path in sorted((HERE / 'k76/fixtures').glob('*.py')):
        code = compile(path.read_bytes(), 'k76/' + path.name, 'exec', dont_inherit=True, optimize=0)
        fixtures[path.stem] = code
        unit, result, source = decompile(path.stem, code)
        for target in RECOVERED.get(path.stem, {}).get(MINOR, ()):
            assert all(o['outcome'] == 'structured' for o in outcome(unit, target)), (path.stem, target, unit)
        for target in REFUSED.get(path.stem, {}).get(MINOR, ()):
            assert all(o['outcome'] != 'structured' and o['reason'] for o in outcome(unit, target)), (path.stem, target, unit)
        snapshot = HERE / 'k76/expected' / TAG / path.name
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(source.read_bytes())
        assert snapshot.read_bytes() == source.read_bytes(), (path.stem, 'snapshot differs')
        rows.append(dict(case=path.stem, structured=unit['structured'], fallback=unit['fallback'], status=result['status'],
                         sha256=hashlib.sha256(source.read_bytes()).hexdigest()))
        print(TAG, path.stem, result['status'], unit['structured'], unit['fallback'], flush=True)

    layout = fixtures['handler_layout']
    if MINOR >= 12:
        # One fact: the line table. Without lines a pass behind a try statement cannot be told from the
        # compiler's try-end marker. (3.11 keeps handlers inline: that pass lies behind them and is the
        # statement's join, which the marker proof does not judge.)
        refused('pass_without_lines', H.rebuild(layout, 'source_pass_after_try',
                lambda f: f.replace(co_linetable=H.no_lines(len(f.co_code)))), 'source_pass_after_try')

        # One fact: the line of the pass. A NOP that carries a line of the protected suite is the marker.
        def pass_on_body_line(f):
            lines, nops = unit_lines(f), [i for i in H.decode(f) if i['name'] == 'NOP']
            body = min(line for line in lines if line is not None and line > f.co_firstlineno)
            assert nops, 'fixture has no pass'
            lines[nops[-1]['offset'] // 2] = body
            return f.replace(co_linetable=line_table(f, lines))
        refused('pass_on_body_line', H.rebuild(layout, 'source_pass_after_try', pass_on_body_line), 'source_pass_after_try')
    if MINOR == 12:
        # One fact: the line table of a try whose protected suite ends with a for loop.
        refused('loop_marker_without_lines', H.rebuild(layout, 'rows',
                lambda f: f.replace(co_linetable=H.no_lines(len(f.co_code)))), 'rows')

        # One fact: the marker's line. A marker moved behind every line of the statement reads as a
        # source pass, but the loop-ended suite still emits its own marker.
        def marker_on_late_line(f):
            lines, rows_ = unit_lines(f), H.decode(f)
            marker = [r for i, r in enumerate(rows_) if r['name'] == 'NOP' and i and rows_[i - 1]['name'] == 'END_FOR']
            assert len(marker) == 1, 'fixture has one try-end marker'
            lines[marker[0]['offset'] // 2] = max(line for line in lines if line is not None) + 1
            return f.replace(co_linetable=line_table(f, lines))
        refused('loop_marker_on_late_line', H.rebuild(layout, 'rows', marker_on_late_line), 'rows')

        # One fact: an exception entry that also covers the marker.
        def marker_covered(f):
            rows_ = H.decode(f)
            marker = [r for i, r in enumerate(rows_) if r['name'] == 'NOP' and i and rows_[i - 1]['name'] == 'END_FOR'][0]
            entries = H.table_parse(f.co_exceptiontable)
            first = min(entries, key=lambda e: e[0])
            assert first[1] == marker['offset'], 'marker follows the protected range'
            first[1] = marker['end']
            return f.replace(co_exceptiontable=H.table_build(sorted(entries)))
        refused('loop_marker_covered', H.rebuild(layout, 'rows', marker_covered), 'rows')
    if MINOR >= 12:
        # One fact: an ordinary jump into the handler block that directly follows the loop.
        def jump_into_dispatch(f):
            rows_ = H.decode(f)
            dispatch = next(i for i, r in enumerate(rows_) if r['name'] == 'PUSH_EXC_INFO')
            test = next(r for r in rows_ if r['name'].startswith('POP_JUMP_IF') and r['target'] is not None
                        and r['offset'] < rows_[dispatch]['offset'])
            raw = bytearray(f.co_code)
            distance = (rows_[dispatch]['offset'] - test['end']) // 2
            assert 0 <= distance < 256
            raw[test['end'] - 2 - 2 * H.caches(__import__('opcode').opmap[test['name']]) + 1] = distance
            return f.replace(co_code=bytes(raw))
        refused('jump_into_dispatch', H.rebuild(layout, 'drain', jump_into_dispatch), 'drain')

        # One fact: the first protected entry ends one instruction early.
        def short_range(f):
            entries = H.table_parse(f.co_exceptiontable)
            first = min(entries, key=lambda e: e[0])
            first[1] -= 2
            assert first[0] < first[1]
            return f.replace(co_exceptiontable=H.table_build(sorted(entries)))
        refused('short_protected_range', H.rebuild(layout, 'drain', short_range), 'drain')

        # One fact: the depth of the handler entry.
        def deeper(f):
            entries = H.table_parse(f.co_exceptiontable)
            min(entries, key=lambda e: e[0])[3] += 1
            return f.replace(co_exceptiontable=H.table_build(sorted(entries)))
        refused('handler_depth', H.rebuild(layout, 'drain', deeper), 'drain')

    # One fact: the target of the latch of an unprotected infinite loop. A jump to a statement in front
    # of the loop header is neither the latch nor a break.
    def latch_in_front(f):
        rows_ = H.decode(f)
        latch = [i for i, r in enumerate(rows_) if r['target'] is not None and r['target'] < i
                 and not r['name'].startswith('POP_JUMP')][-1]
        raw = E.encode_jump(f, rows_, latch, 1)
        assert raw is not None
        return f.replace(co_code=raw)
    refused('latch_in_front_of_loop', H.rebuild(fixtures['loop_exits'], 'scan', latch_in_front), 'scan')

    # ---- hole closure: single edits that were accepted with a mismatch before the K76 review fixes ----
    hole = fixtures['hole_closure']

    def edited(case, fixture, name, pick):
        """pick(rows, code) returns edits (edits.py tuples); every applicable one must be refused."""
        base = [c for c in H.tree(fixture) if c.co_name == name][0]
        count = 0
        for m in pick(H.decode(base), base):
            if E.apply(base, m) is None:
                continue
            count += 1
            refused('%s_%d' % (case, count), H.rebuild(fixture, name, lambda f, m=m: E.apply(f, m)), name, fixture)
        assert count, (case, 'no applicable edit')

    def backward(rows_):
        return [i for i, r in enumerate(rows_) if r['target'] is not None and r['target'] < i
                and not r['name'].startswith('POP_JUMP') and r['name'] != 'FOR_ITER']
    if MINOR == 13:
        # A constant operand of a test in front of the loop: the table order then selects the else
        # spelling, whose suite ends with a leaving branch but has no try-end marker.
        edited('leaving_else_constant', hole, 'parse_items',
               lambda rows_, f: [('const', next(i for i, r in enumerate(rows_) if r['name'] == 'LOAD_CONST'
                                                 and f.co_consts[r['arg']] == ']'), 0)])
        # The handler's break retargeted to the statement behind the try: a fall-through keeps the
        # interruptible jump kind of a source loop transfer.
        edited('handler_exit_kind', layout, 'pages',
               lambda rows_, f: [('jump', next(i for i, r in enumerate(rows_) if i and rows_[i - 1]['name'] == 'POP_EXCEPT'
                                               and r['target'] is not None),
                                  next(i for i, r in enumerate(rows_) if r['name'] == 'END_FOR'
                                       and rows_[i + 1]['name'] == 'POP_TOP' and rows_[i + 2]['name'] != 'RETURN_CONST') + 2)])
    if MINOR == 12:
        # The latch of the loop retargeted into the handler block (its return behind POP_EXCEPT).
        edited('jump_into_handler_block', hole, 'reap',
               lambda rows_, f: [('jump', backward(rows_)[0], next(i for i, r in enumerate(rows_) if r['name'] == 'POP_EXCEPT') + 1)])
    if MINOR == 12:
        # The break of the loop retargeted to the final return: the handler's own exit then lies behind
        # the latch and would be read as the handler falling through.
        edited('handler_leaves_behind_latch', layout, 'pages',
               lambda rows_, f: [('jump', next(i for i, r in enumerate(rows_) if r['name'] == 'JUMP_FORWARD'),
                                  next(i for i, r in enumerate(rows_) if r['name'] == 'RETURN_CONST'))])
    if MINOR in (10, 11):
        # An unprotected infinite loop behind an inline try: its continue retargeted in front of the try.
        edited('loop_exit_in_front_of_try', hole, 'loop_after_try',
               lambda rows_, f: [('jump', i, 0) for i in backward(rows_)])
    # An inner infinite loop followed by a statement of the outer loop: its continue retargeted to the
    # outer header or to the outer latch is not a break.
    if MINOR <= 13:
        edited('inner_exit_to_outer_loop', hole, 'nested_forever',
               lambda rows_, f: [('jump', backward(rows_)[0], t) for t in (0, 1, len(rows_) - 1)])

    edits = dict(skipped=True)
    if not a.skip_edits:
        totals, accepted = {}, set()
        for stem in EDITED:
            seed = HERE / 'k76/fixtures' / (stem + '.py')
            for name, text in E.functions(seed):
                base = [c for c in E.tree(H.module(text)) if c.co_name == name][0]
                muts = [('none',)] + E.mutations(base)
                for at in range(0, len(muts), 150):
                    part = muts[at:at + 150]
                    result, _ = E.run_batch(driver, work, 'edit_%s_%d' % (name, at), name, text, part, False)
                    for r in result:
                        totals[r['status']] = totals.get(r['status'], 0) + 1
                        # 'failed' is the driver's refusal of a damaged body (for example a stack underflow).
                        assert r['status'] != 'driver_failed', (name, r)
                        if r['status'] == 'MISMATCH':
                            accepted.add((name, tuple(r['m'])))
                print(TAG, 'edits', name, len(muts), totals, flush=True)
        assert accepted == KNOWN_OPEN.get(MINOR, set()), ('accepted mismatching edits differ from the known open set',
                                                          sorted(accepted ^ KNOWN_OPEN.get(MINOR, set())))
        edits = totals
    (work / 'summary.json').write_text(json.dumps(dict(release=TAG, rows=rows, edits=edits), indent=2) + '\n')
    print(TAG, 'K76 cases', len(rows), 'edits', edits, flush=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

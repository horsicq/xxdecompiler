# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K81 controls and single-fact edits.

k81/sources (3.6/3.7): bound handlers (`except E as name`) whose suite always
returns or raises, the handler-only `for` loops they leave behind, try statements
at the end of an if arm whose exits the peephole pass threaded to the jump over
the else arm, and try/except/else statements with a returning or raising handler.
k81/orelse (3.6-3.8): try/except/else statements whose else suite holds another
protected statement.

Every control must be recovered completely and verify strictly. Every edit
changes one fact of the compiled function and must be refused or verify
strictly; the edits marked required must be refused. Nothing here is imported
or executed."""
import ctypes
if hasattr(ctypes, 'windll'):
    ctypes.windll.kernel32.SetErrorMode(0x8003)
import argparse, collections, json, opcode, subprocess, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_k40_legacy import changed, child, with_child, decode, assemble, write_pyc, run, verdict, entry
from test_k77 import mutations, shifted
MINOR = sys.version_info[1]
HAS = opcode.opmap.__contains__
PLAIN = ('JUMP_ABSOLUTE', 'JUMP_FORWARD')
CLOSES = ('POP_BLOCK', 'POP_EXCEPT', 'END_FINALLY')
NAMES = ('STORE_FAST', 'DELETE_FAST', 'LOAD_FAST')
STORES = ('STORE_FAST', 'STORE_NAME', 'STORE_GLOBAL', 'STORE_DEREF')
DELETES = ('DELETE_FAST', 'DELETE_NAME', 'DELETE_GLOBAL', 'DELETE_DEREF')
# K77 edits that I12 accepted on shapes outside K81 (see reports/K81.md, "Defects found in I12"). I14 closed the last
# one (the SETUP_LOOP operand of a loop in the else suite: "legacy else-suite loop ends behind the suite"), so the
# edit runs again and must not be accepted with a mismatch.
PINNED = set()


def k81_mutations(root):
    """(label, code, required refusal): the facts the K81 proofs read that the K77 edits do not change."""
    c = child(root, 'f')
    rows = decode(c)
    targets = sorted(set(r[2] for r in rows if r[2] is not None))
    for i, row in enumerate(rows):
        edits = []
        if row[0] in PLAIN and row[2] is not None and row[2] > i:
            # The compiler's spelling of an exit: JUMP_FORWARD from the source, JUMP_ABSOLUTE only after threading.
            edits.append(('jump-kind', PLAIN[row[0] == PLAIN[0]], row[1], row[2], True))
        if row[0] in PLAIN and row[2] is not None:
            for t in targets:
                if t != row[2] and abs(t - row[2]) > 1 and (row[0] == 'JUMP_ABSOLUTE' or t > i):
                    edits.append(('target-to-%03d' % t, row[0], row[1], t, False))
                    if t > i:
                        edits.append(('target-to-%03d-kind' % t, PLAIN[row[0] == PLAIN[0]], row[1], t, False))
            # Round 2: instructions that are no label: around the old target, at and behind every other plain jump
            # (the statement-end jump, a latch, the latch of an enclosing loop) and behind every END_FINALLY.
            near = set(row[2] + d for d in (-3, -2, 2, 3))
            near |= set(j + d for j, r in enumerate(rows) if r[0] in PLAIN and j != i for d in (0, 1))
            near |= set(j + 1 for j, r in enumerate(rows) if r[0] == 'END_FINALLY')
            for t in sorted(near - set(targets) - {row[2], row[2] - 1, row[2] + 1, i}):
                if 0 <= t < len(rows) and (row[0] == 'JUMP_ABSOLUTE' or t > i):
                    edits.append(('retarget-%03d' % t, row[0], row[1], t, False))
                    if t > i:
                        edits.append(('retarget-%03d-kind' % t, PLAIN[row[0] == PLAIN[0]], row[1], t, False))
            # An exit that falls through instead.
            edits.append(('jump-erased', 'NOP', 0, None, False))
        if row[0] == 'RAISE_VARARGS':
            edits.append(('raise-as-pop', 'POP_TOP', 0, None, False))
            edits.append(('raise-as-return', 'RETURN_VALUE', 0, None, False))
            if row[1] == 1:
                edits.append(('raise-bare', row[0], 0, None, False))
        if row[0] == 'RETURN_VALUE':
            edits.append(('return-as-pop', 'POP_TOP', 0, None, False))
            if i + 3 < len(rows) and [r[0] for r in rows[i + 1:i + 4]] == ['LOAD_CONST', 'STORE_FAST', 'DELETE_FAST']:
                # Only the return in front of a name cleanup: behind a raise the compiler keeps the block closes.
                # (I12 accepts a RAISE_VARARGS in place of other returns of a function with a try statement.)
                edits.append(('return-as-raise', 'RAISE_VARARGS', 1, None, True))
        if row[0] in NAMES:
            for other in range(c.co_nlocals):
                if other != row[1]:
                    edits.append(('name-%d' % other, row[0], other, None, row[0] != 'LOAD_FAST' and i + 1 < len(rows)
                                  and (rows[i + 1][0] in ('DELETE_FAST', 'END_FINALLY'))))
            if row[0] == 'STORE_FAST':
                edits.append(('store-as-pop', 'POP_TOP', 0, None, False))
        # Round 2: the kind of the binding store/delete, not only its operand.
        cleanup = i + 1 < len(rows) and rows[i + 1][0] in ('END_FINALLY',) + DELETES or rows[i - 1][0] == 'LOAD_CONST' and row[0] in STORES
        if row[0] in STORES + DELETES and cleanup:
            for other in (STORES if row[0] in STORES else DELETES):
                limit = dict(FAST=c.co_nlocals, NAME=len(c.co_names), GLOBAL=len(c.co_names), DEREF=len(c.co_cellvars) + len(c.co_freevars))[other.split('_')[1]]
                if other != row[0] and HAS(other) and limit:
                    edits.append(('kind-' + other, other, min(row[1], limit - 1), None, True))
        if row[0] == 'LOAD_CONST' and (rows[i - 1][0] in ('POP_BLOCK', 'POP_EXCEPT', 'LOAD_CONST')
                                       or (i + 2 < len(rows) and rows[i + 1][0] == 'STORE_FAST' and rows[i + 2][0] == 'DELETE_FAST')):
            # Only the None constants of the name cleanup protocol; operand constants belong to other proofs.
            for other in range(len(c.co_consts)):
                if other != row[1]:
                    edits.append(('const-%d' % other, row[0], other, None, False))
        if row[0] == 'END_FINALLY':
            edits.append(('end-as-pop', 'POP_TOP', 0, None, True))
        if row[0] == 'POP_EXCEPT':
            edits.append(('pop-except-as-block', 'POP_BLOCK', 0, None, True))
        if row[0] == 'POP_BLOCK':
            edits.append(('pop-block-as-except', 'POP_EXCEPT', 0, None, True))
        for label, name, arg, target, required in edits:
            fresh = [x[:] for x in rows]
            fresh[i] = [name, arg, target]
            try:
                code = assemble(fresh)
            except AssertionError:
                continue
            yield '%03d-%s' % (i, label), with_child(root, 'f', changed(c, co_code=code)), required
    for i, row in enumerate(rows[:-1]):
        # Two neighbours exchanged: block closes, cleanup stores and exits have one order per release.
        nxt = rows[i + 1]
        if {row[0], nxt[0]} == {'POP_TOP', 'POP_EXCEPT'}:
            continue  # the statement/restore order of an unbound handler is not a K81 fact (I12 accepts the exchange)
        if (row[0] in CLOSES or nxt[0] in CLOSES) and row[0] != nxt[0] and i + 1 not in targets:
            fresh = [x[:] for x in rows]
            fresh[i], fresh[i + 1] = fresh[i + 1], fresh[i]
            try:
                code = assemble(fresh)
            except AssertionError:
                continue
            yield '%03d-swapped' % i, with_child(root, 'f', changed(c, co_code=code)), False
    for i, row in enumerate(rows):
        # One more close in front of a handler exit, a return or a raise.
        if row[0] in PLAIN or row[0] in ('RETURN_VALUE', 'RAISE_VARARGS'):
            for name in ('POP_BLOCK', 'POP_EXCEPT'):
                try:
                    code = assemble(shifted(rows, i, [[name, 0, None]]))
                except AssertionError:
                    continue
                yield '%03d-k81-extra-%s' % (i, name), with_child(root, 'f', changed(c, co_code=code)), False
        # A dead copy of the exit behind a return or raise (the 3.6/3.7 compiler keeps one only behind a raise).
        if row[0] in PLAIN and i and rows[i - 1][0] in ('RETURN_VALUE', 'RAISE_VARARGS') and i not in targets:
            fresh = [x[:] for x in rows]
            del fresh[i]
            for r in fresh:
                if r[2] is not None and r[2] > i:
                    r[2] -= 1
            try:
                code = assemble(fresh)
            except AssertionError:
                continue
            yield '%03d-dead-exit-removed' % i, with_child(root, 'f', changed(c, co_code=code)), False
    # Round 2: the line table. One line step more or less, the last entry dropped, one address step moved.
    table = bytes(c.co_lnotab)
    for at in range(0, len(table), 2):
        for label, fresh in (('line+1', table[:at + 1] + bytes([(table[at + 1] + 1) & 127]) + table[at + 2:]),
                             ('addr+2', table[:at] + bytes([(table[at] + 2) & 255]) + table[at + 1:])):
            yield 'lnotab-%03d-%s' % (at, label), with_child(root, 'f', changed(c, co_lnotab=fresh)), False
    if len(table) >= 2:
        yield 'lnotab-short', with_child(root, 'f', changed(c, co_lnotab=table[:-2])), False


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--explore', action='store_true')
    p.add_argument('--only')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    expected = HERE / 'k81/expected' / ('py3%d' % MINOR)
    if a.update_snapshots:
        expected.mkdir(parents=True, exist_ok=True)
    records, bad = [], []
    pinned = expected / 'reasons.json'
    reasons = json.loads(pinned.read_text()) if pinned.exists() and not a.update_snapshots else {}

    def check(name, code, positive, required=False):
        pyc, out = a.work / (name + '.pyc'), a.work / (name + '.py')
        write_pyc(pyc, code)
        u = run(a.driver, pyc, out)
        v = verdict(code, u, out)
        f = entry(u, 'f')
        failures = []
        if v['status'] not in ('verified', 'incomplete') or any(x['status'] == 'mismatch' for x in v['code_objects']):
            failures.append('strict mismatch or compilation failure')
        if positive and (not u['complete'] or v['status'] != 'verified'):
            failures.append('control not complete')
        if required and f['outcome'] == 'structured':
            failures.append('required refusal accepted')
        parent = entry(u, '<module>')
        if positive and parent['outcome'] != 'structured':
            failures.append('module object not structured: ' + parent.get('reason', ''))
        if required:
            # The refusal, its reason, the module object and the comparison status are pinned per case.
            got = [f.get('reason', ''), parent['outcome'], v['status']]
            if a.update_snapshots:
                reasons[name] = got
            elif name in reasons:
                if reasons[name] != got:
                    failures.append('pinned refusal changed: %r -> %r' % (reasons[name], got))
            elif not a.explore:
                failures.append('refusal not pinned')
            if not f.get('reason'):
                failures.append('refusal without a reason')
        records.append(dict(case=name, kind='control' if positive else 'required refusal' if required else 'single-fact edit',
                            outcome=f['outcome'], reason=f.get('reason', ''), status=v['status'], failures=failures))
        if failures:
            bad.append(dict(case=name, failures=failures, unit=u, comparison=v))
            print('BAD', name, failures, f.get('reason', ''), flush=True)
        if positive and not failures:
            report = a.work / (name + '.unit.json')
            report.write_text(json.dumps(u))
            cli = subprocess.run([sys.executable, '-I', '-B', str(HERE / 'compare_code.py'), '--original', str(pyc), '--source', str(out),
                                  '--unit-report', str(report), '--json'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60,
                                 creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            assert not cli.returncode, (name, cli.stdout, cli.stderr)
        return out

    groups = ['orelse'] + (['sources'] if MINOR <= 7 else [])
    for group in groups:
        for fixture in sorted((HERE / 'k81' / group).glob('*.py')):
            if a.only and a.only not in fixture.stem:
                continue
            code = compile(fixture.read_bytes(), fixture.name, 'exec', dont_inherit=True, optimize=0)
            names = [row[0] for row in decode(child(code, 'f'))]
            assert 'SETUP_EXCEPT' in names or 'SETUP_FINALLY' in names, fixture
            stem = group + '-' + fixture.stem
            out = check(stem, code, True)
            snapshot = expected / (group + '-' + fixture.name)
            if a.update_snapshots:
                snapshot.write_bytes(out.read_bytes())
            if snapshot.exists():
                assert snapshot.read_bytes() == out.read_bytes(), ('snapshot', snapshot)
            elif not a.explore:
                raise AssertionError(('missing snapshot', snapshot))
            seen = set()
            for prefix, source in (('', mutations), ('k81-', k81_mutations)):
                for label, mutant, required in source(code):
                    label = prefix + label
                    assert label not in seen, (stem, label)
                    seen.add(label)
                    if (stem, label) in PINNED:
                        continue
                    check(stem + '-' + label, mutant, False, required)
    if a.update_snapshots and not a.only:
        pinned.write_text(json.dumps(reasons, indent=0, sort_keys=True) + '\n')
    counts = collections.Counter(r['kind'] for r in records)
    accepted = sum(1 for r in records if r['kind'] == 'single-fact edit' and r.get('outcome') == 'structured')
    (a.work / 'summary.json').write_text(json.dumps(dict(release='py3%d' % MINOR, cases=len(records), counts=counts,
                                                           accepted_edits=accepted, failures=bad, rows=records), indent=2) + '\n')
    print('py3%d K81 cases=%d %s accepted_edits=%d failures=%d' % (MINOR, len(records), dict(counts), accepted, len(bad)), flush=True)
    assert a.explore or not bad, bad[:3]


if __name__ == '__main__':
    main()

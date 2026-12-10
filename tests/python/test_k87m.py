# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K87 on 3.10-3.12: with statements that return a constant or raise before
statements behind the with, a with inside a bare-handler try, bare handlers in
while loops, a for loop whose try suite breaks, and module code ending with a
loop or if statement and `pass` (compile only).

Controls: the recovered functions compare equal with the strict comparator and
the driver output equals the per-release snapshot. Edits: every single-fact
edit (k76/edits.py) of the K87 functions is either refused or compares equal.
Nothing is imported or executed.
"""
import argparse, json, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / 'k76'))
import test_proof_gaps as H
import edits as E

MINOR = sys.version_info[1]
TAG = 'py%d%d' % sys.version_info[:2]
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
SOURCES = HERE / 'k87/sources'
MODERN = ('with_exits', 'loop_handlers', 'module_tail', 'module_tail_if')
# Functions that must be recovered and compare equal, per release.
RECOVERED = {
    'with_exits': {10: ('first_size', 'first_name', 'refuse', 'refuse_named', 'guarded', 'guarded_named')},
    'loop_handlers': {11: ('poll', 'poll_until', 'poll_forever', 'scan', 'scan_named'),
                      12: ('poll', 'poll_until', 'poll_forever')},
}
# Module code that must be recovered and compare equal, per release.
MODULES = {'module_tail': (11, 12), 'module_tail_if': (10, 11, 12)}
# Functions swept with every single-fact edit, per release.
EDITED = {
    10: (('with_exits', ('first_size', 'refuse', 'guarded')),),
    11: (('loop_handlers', ('poll_until', 'scan', 'retry')),),
    12: (('loop_handlers', ('poll_until', 'retry')),),
}
# Accepted mismatching edits that the F1 base driver (F1/work/F1/f6-driver.exe)
# accepts too; K87 leaves them open (reports/K87.md). They are not in EDITED.


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--skip-edits', action='store_true')
    a = p.parse_args()
    assert sys.version_info[0] == 3 and 10 <= MINOR <= 12, 'releases 3.10-3.12 only'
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

    for stem in MODERN:
        path = SOURCES / (stem + '.py')
        code = compile(path.read_bytes(), 'k87/' + path.name, 'exec', dont_inherit=True, optimize=0)
        unit, result, source = decompile(stem, code)
        for target in RECOVERED.get(stem, {}).get(MINOR, ()):
            assert all(o['outcome'] == 'structured' for o in outcome(unit, target)), (stem, target, unit)
        if MINOR in MODULES.get(stem, ()):
            assert result['status'] == 'verified', (stem, result)
        snapshot = HERE / 'k87/expected' / TAG / path.name
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(source.read_bytes())
        assert snapshot.read_bytes() == source.read_bytes(), (stem, 'snapshot differs')
        rows.append(dict(case=stem, structured=unit['structured'], fallback=unit['fallback'], status=result['status']))
        print(TAG, stem, result['status'], unit['structured'], unit['fallback'], flush=True)

    # ---- py_k87_root_shared_exit: one fact, the target of a jump of the module code ----
    # Every retargeted conditional or plain jump of the module either is
    # refused or compares equal (decompile() asserts it).
    for stem in ('module_tail', 'module_tail_if'):
        path = SOURCES / (stem + '.py')
        code = compile(path.read_bytes(), 'k87/' + path.name, 'exec', dont_inherit=True, optimize=0)
        rows_ = H.decode(code)
        cases = 0
        for index, row in enumerate(rows_):
            if row['target'] is None or not row['name'].startswith(('POP_JUMP', 'JUMP')):
                continue
            for target_index in range(len(rows_)):
                if rows_[target_index]['offset'] == row['target']:
                    continue
                raw = E.encode_jump(code, rows_, index, target_index)
                if raw is None:
                    continue
                unit, result, _ = decompile('%s_jump_%d_%d' % (stem, index, target_index), code.replace(co_code=raw))
                cases += 1
        rows.append(dict(case=stem + '-jumps', edits=cases))
        print(TAG, stem, 'jump edits', cases, flush=True)

    edits = None
    if not a.skip_edits:
        totals = {}
        accepted = set()
        for stem, names in EDITED.get(MINOR, ()):
            for name, text in E.functions(SOURCES / (stem + '.py')):
                if name not in names:
                    continue
                base = [c for c in E.tree(H.module(text)) if c.co_name == name][0]
                muts = [('none',)] + E.mutations(base)
                for at in range(0, len(muts), 150):
                    part = muts[at:at + 150]
                    result, _ = E.run_batch(driver, work, 'edit_%s_%d' % (name, at), name, text, part, False)
                    for r in result:
                        totals[r['status']] = totals.get(r['status'], 0) + 1
                        assert r['status'] != 'driver_failed', (name, r)
                        if r['status'] == 'MISMATCH':
                            accepted.add((name, tuple(r['m'])))
                print(TAG, 'edits', name, len(muts), totals, flush=True)
        assert not accepted, ('accepted mismatching edits', sorted(accepted))
        edits = totals
    (work / 'summary.json').write_text(json.dumps(dict(release=TAG, rows=rows, edits=edits), indent=2) + '\n')
    print(TAG, 'K87 cases', len(rows), 'edits', edits, flush=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

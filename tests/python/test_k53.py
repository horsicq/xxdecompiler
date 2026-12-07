# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K53 compile-only fixtures and hand-mutated counterexamples (3.10-3.13).

Proofs covered: a compound while body that joins at its cloned latch test, a
conditional value after an if that leaves through continue/break, a decision
whose last test leaves on true ("not c"), a positive chained comparison with a
terminal true suite (and its copied continuation), copied expression-statement
value tails, and the table-order models (with-exit None, named-handler cleanup
None, try/except/else in 3.11+). Every fixture must be complete, strictly
verified and equal to its snapshot; every mutation must be refused (fallback
with a reason) or verify strictly. Nothing is executed or imported: sources
are compiled, outputs are compared.
"""
import argparse
import collections
import dis
import json
import opcode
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
# try_else needs the 3.11 protected-region proof, which is outside K53.
FIXTURE_RELEASES = {'try_else': (10, 11, 12, 13)}  # K79: 3.11 recovers the else suite in front of the threaded latch


def function(module, name):
    for c in module.co_consts:
        if type(c) is types.CodeType:
            if c.co_name == name:
                return c
            found = function(c, name)
            if found is not None:
                return found
    return None


def patch_args(code, change):
    """Rewrite instruction arguments in place (same length, no EXTENDED_ARG);
    keeps the line and exception tables. change(name, arg) -> new arg."""
    raw = bytearray(code.co_code)
    for ins in dis.get_instructions(code):
        if ins.arg is None:
            continue
        new = change(ins.opname, ins.arg)
        if new != ins.arg:
            assert 0 <= new < 256 and (ins.offset == 0 or raw[ins.offset - 2] != opcode.EXTENDED_ARG), ins
            raw[ins.offset + 1] = new
    return code.replace(co_code=bytes(raw))


def swap_constants(code, first, second):
    consts = list(code.co_consts)
    i, j = first, second
    consts[i], consts[j] = consts[j], consts[i]
    def change(name, arg):
        if name in ('LOAD_CONST', 'RETURN_CONST'):
            return j if arg == i else i if arg == j else arg
        return arg
    return patch_args(code, change).replace(co_consts=tuple(consts))


def swap_names(code, first, second):
    names = list(code.co_names)
    i, j = names.index(first), names.index(second)
    names[i], names[j] = names[j], names[i]
    shifted = {'LOAD_GLOBAL'} if MINOR >= 11 else set()
    if MINOR >= 12:
        shifted |= {'LOAD_ATTR', 'LOAD_SUPER_ATTR'}
    def change(name, arg):
        if name not in [opcode.opname[o] for o in dis.hasname]:
            return arg
        index, low = (arg >> 1, arg & 1) if name in shifted else (arg, None)
        index = j if index == i else i if index == j else index
        return (index << 1) | low if low is not None else index
    return patch_args(code, change).replace(co_names=tuple(names))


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
    for path in sorted((HERE/'k53/src').glob('*.py')):
        code = compile(path.read_bytes(), 'k53/' + path.name, 'exec', dont_inherit=True, optimize=0)
        seeds[path.stem] = code
        if MINOR in FIXTURE_RELEASES.get(path.stem, (10, 11, 12, 13)):
            check(path.stem, code, snapshot=HERE/'k53/expected'/tag/path.name)
        else:
            check(path.stem, code, refused='copy_attributes')

    # 1. Compound while: the body's join jump enters the middle of the cloned
    # latch test instead of its start.
    def join_into_latch(code):
        rows_ = decode(code)
        forward = [i for i, r in enumerate(rows_) if r['name'] == 'JUMP_FORWARD']
        rows_[forward[-1]]['target'] += 1
        return recode(code, rows_)
    check('while_join_into_latch', rebuild(seeds['compound_while'], 'skip_spaces', join_into_latch),
          refused='skip_spaces', allow_verified=True)

    # 2. Conditional value after a loop-exit if: the guard's jump enters the
    # value's second arm directly (a second entry with another stack).
    def guard_into_arm(code):
        rows_ = decode(code)
        tests = [i for i, r in enumerate(rows_) if r['name'].startswith('POP_JUMP')]
        arm = next(i for i, r in enumerate(rows_) if r['name'] == 'LOAD_CONST' and code.co_consts[r['arg']] == 1.0)
        rows_[tests[0]]['target'] = arm
        return recode(code, rows_)
    check('value_guard_into_arm', rebuild(seeds['loop_values'], 'weights', guard_into_arm), refused='weights')

    # 3. Negated last term: an identity leaf cannot be spelled "not (a is b)"
    # (the compiler emits `is not`, another opcode).
    def identity_last(code):
        rows_ = decode(code)
        last = max(i for i, r in enumerate(rows_) if r['name'].startswith('POP_JUMP'))
        cut = last - 1 if rows_[last - 1]['name'] == 'TO_BOOL' else last
        assert rows_[cut - 1]['name'] == 'LOAD_FAST', rows_[cut - 1]
        rows_[cut:last] = [dict(name='LOAD_FAST', arg=0, target=None), dict(name='IS_OP', arg=0, target=None)]
        shift = 2 - (last - cut)
        for r in rows_:
            if r['target'] is not None and r['target'] >= last:
                r['target'] += shift
        return recode(code, rows_, co_stacksize=code.co_stacksize + 1)
    check('negated_last_identity', rebuild(seeds['decisions'], 'pick', identity_last), refused='pick')

    # 4. Terminal chain: the copied continuation loads another local than the
    # continuation it stands for.
    def other_copy(code):
        rows_ = decode(code)
        loads = [i for i, r in enumerate(rows_) if r['name'] == 'LOAD_FAST' and r['arg'] == 1]
        rows_[loads[-1]]['arg'] = 0
        return recode(code, rows_)
    check('chain_other_copy', rebuild(seeds['decisions'], 'clamp_code', other_copy), refused='clamp_code',
          allow_verified=True)

    # 5. Terminal chain: the true suite's own exit is a jump into the
    # continuation instead of a frame exit.
    def body_escape(code):
        rows_ = decode(code)
        pops = [i for i, r in enumerate(rows_) if r['name'] == 'POP_TOP']
        cleanup = pops[0]
        rows_[cleanup - 1:cleanup] = [dict(name='JUMP_FORWARD', arg=0, target=cleanup + 1)]
        return recode(code, rows_)
    check('chain_body_escape', rebuild(seeds['decisions'], 'clamp_code', body_escape), refused='clamp_code',
          allow_verified=True)

    # 6. Copied expression tail: the second copy returns another constant.
    def other_tail(code):
        rows_ = decode(code)
        nones = [i for i, r in enumerate(rows_) if r['name'] in ('LOAD_CONST', 'RETURN_CONST') and code.co_consts[r['arg']] is None]
        consts = code.co_consts + ('other',)
        rows_[nones[-1]]['arg'] = len(consts) - 1
        return recode(code, rows_, co_consts=consts)
    check('value_tail_other_return', rebuild(seeds['value_tails'], 'report', other_tail), refused='report',
          allow_verified=True)

    # 7. Table order, with exit: None allocated after 'wb' is another compiler
    # history; neither traversal reproduces it.
    def none_after(code):
        return swap_constants(code, code.co_consts.index(None), code.co_consts.index('wb'))
    check('with_none_permuted', rebuild(seeds['table_order'], 'copy_bytes', none_after), refused='copy_bytes')

    # 8. Table order, named handler cleanup: None allocated after False.
    def handler_after(code):
        return swap_constants(code, code.co_consts.index(None), code.co_consts.index(False))
    check('handler_none_permuted', rebuild(seeds['table_order'], 'is_folder', handler_after), refused='is_folder')

    # 9. Table order, try/except/else: the handler type is allocated before
    # the call that both spellings visit later.
    def names_swapped(code):
        return swap_names(code, 'setattr', 'AttributeError')
    check('try_else_names_swapped', rebuild(seeds['try_else'], 'copy_attributes', names_swapped),
          refused='copy_attributes', allow_verified=True)

    # 10. Try/except/else: the handler falls through into the code after the
    # try (its jump enters the call instead of the loop header), so the else
    # spelling would be another program and the continuation spelling has
    # another table order. 3.12+ lay the handlers out after that code.
    if MINOR >= 12:
        def handler_into_call(code):
            rows_ = decode(code)
            call = next(i for i, r in enumerate(rows_) if r['name'] == 'LOAD_GLOBAL' and code.co_names[r['arg'] >> 1] == 'setattr')
            back = [i for i, r in enumerate(rows_) if r['name'] == 'JUMP_BACKWARD']
            rows_[back[-1]]['target'] = call
            mutated = recode(code, rows_)
            assert len(mutated.co_code) == len(code.co_code)
            return mutated
        check('try_else_handler_falls_through', rebuild(seeds['try_else'], 'copy_attributes', handler_into_call),
              refused='copy_attributes')

    report = dict(interpreter=oracle.fingerprint(), counts=dict(counts), rows=rows)
    (args.work/'report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(tag, json.dumps(dict(counts), sort_keys=True))


if __name__ == '__main__':
    main()

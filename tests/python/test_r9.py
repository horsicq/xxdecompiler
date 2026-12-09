# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Required R9 refusals and strictly verified controls. Compile only."""
import argparse, json, opcode, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
MINOR = sys.version_info[1]
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE / ('k66' if MINOR <= 10 else 'k76')))
if MINOR <= 10:
    import blockedit as E
else:
    import edits as E
from sweep_batches import run_isolated
original_apply = E.apply


def apply(code, mutation):
    if mutation[0] != 'unchecked': return original_apply(code, mutation)
    row = E.H.decode(code)[mutation[1]]
    if row['name'] != 'LOAD_FAST_CHECK' or row['arg'] >= 256: return None
    raw = bytearray(code.co_code)
    raw[row['offset']] = opcode.opmap['LOAD_FAST']
    return code.replace(co_code=bytes(raw))


E.apply = apply


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    failures, records = [], []

    def check(seed, name, mutation=('none',), want='verified'):
        text = dict(E.functions(HERE / seed))[name]
        stem = '%03d_%s' % (len(records), name)
        def batch(stem, name, text, part):
            args = [a.driver.resolve(), a.work, stem, name, text, part]
            if MINOR >= 11: args.append(False)
            return E.run_batch(*args)
        batches = run_isolated(batch, stem, name, text, [mutation])
        rows = [r for result, _ in batches for r in result]
        records.append(dict(seed=seed, name=name, mutation=list(mutation), want=want, rows=rows))
        if len(rows) != 1 or (want == 'verified' and rows[0]['status'] != 'verified') or (
                want == 'refused' and rows[0]['status'] not in ('fallback', 'failed')) or (
                want == 'nocrash' and rows[0]['status'] not in ('fallback', 'failed', 'verified')):
            failures.append(records[-1])

    controls = 'r9/sources/spelling.py'
    # R9 crashes: I12 read NULL region tables (py_tail_condition -> loop_header)
    # after the legacy block-stack replay failed without a diagnostic. Each
    # observed access violation must now be a refusal; the other releases of
    # the same edits must neither crash nor be accepted with wrong source.
    # Every access violation I12 showed in R9's full-fixture sweeps (rows with
    # exit 0xC0000005), with the releases on which it crashed.
    if 6 <= MINOR <= 10:
        crashes = [('open_spans/src/suite_statements.py', 'take_slot', ('swap', 17), {6}),
                   ('k80/sources/round2.py', 'guarded_insert', ('kind', 6, 'SETUP_ASYNC_WITH'), {7, 8, 9}),
                   ('k80/sources/round2.py', 'guarded_insert', ('kind', 7, 'SETUP_ASYNC_WITH'), {6}),
                   ('open_spans/src/plain_statements.py', 'parse_width', ('kind', 13, 'SETUP_ASYNC_WITH'), {7, 8, 9, 10}),
                   ('open_spans/src/plain_statements.py', 'probe_stack', ('kind', 15, 'SETUP_ASYNC_WITH'), {7, 8, 9}),
                   ('k67/src/decisions.py', 'negative_guard', ('kind', 5, 'SETUP_ASYNC_WITH'), {6}),
                   ('k67/src/decisions.py', 'negative_guard', ('kind', 4, 'SETUP_ASYNC_WITH'), {10}),
                   ('k67/src/protected_loops.py', 'compound_while', ('kind', 5, 'SETUP_ASYNC_WITH'), {10})]
        for seed, name, mutation, crashed in crashes:
            if MINOR in crashed:
                check(seed, name, mutation, 'refused')
    for name in ('ordinary_call', 'negative_member', 'different_lambdas', 'explicit_tuple',
                 'common_exit', 'genuine_else', 'bound_local', 'member_decision', 'identity_decision'):
        check(controls, name)
    if MINOR <= 10:
        check('py27defs/src/functions.py', 'distinct_lines', want='refused')
    if MINOR == 10:
        check('k55_history/src/siblings_call.py', 'f', want='refused')
        check('binding_tail/src/shared_returns.py', 'shared_arm', want='refused')
    if MINOR in (10, 11):
        for name in ('positional', 'folded_history'):
            check('legacy_strict/fixtures/folded_slots.py', name, want='refused')
    if MINOR in (8, 9):
        check(controls, 'short_handler')
        check('k55_history/src/wide_line_refusal.py', 'f', want='refused')
    if MINOR == 9:
        check(controls, 'empty_manager')
        check('fixtures/src/p8/none_with.py', 'f', want='refused')
        check('py314b/fixtures/with_more.py', 'return_none', want='refused')
    if MINOR >= 10:
        check(controls, 'constant_in_manager')
        check(controls, 'constant_after_manager')
    if MINOR in (10, 12, 13, 14):
        if MINOR != 14: check('k80/sources/round2.py', 'locked_bare_return')
        pc = {10: 32, 12: 29, 13: 29, 14: 36}[MINOR]
        check('k80/sources/round2.py', 'locked_bare_return', ('const', pc, 0), 'refused')
    if MINOR >= 11:
        for name in ('direct', 'local', 'computed'):
            check('k54/fixtures/detached_calls.py', name, want='refused')
        compile_module = E.H.module
        def imported_module(text, name='<r9-import>'):
            return compile_module('import invented_backend as codec\n' + text, name)
        E.H.module = imported_module
        try:
            check(controls, 'import_shadow')
        finally:
            E.H.module = compile_module
    if 8 <= MINOR <= 14:
        seed = 'legacy_history/sources/negative.py'
        check(seed, 'wide_folded_table')
        text = dict(E.functions(HERE / seed))['wide_folded_table']
        base = next(c for c in E.tree(compile(text, '<r9>', 'exec', dont_inherit=True, optimize=0)) if c.co_name == 'wide_folded_table')
        ops = E.decode(base) if MINOR <= 10 else E.H.decode(base)
        pc = next(i for i, op in enumerate(ops) if op['name'] == 'LOAD_CONST' and type(base.co_consts[op['arg']]) is tuple)
        other = next(i for i, value in enumerate(base.co_consts) if type(value) is tuple and i != ops[pc]['arg'])
        check(seed, 'wide_folded_table', ('const', pc, other), 'refused')
    if MINOR == 11:
        text = dict(E.functions(HERE / controls))['common_exit']
        base = next(c for c in E.tree(compile(text, '<r9>', 'exec', dont_inherit=True, optimize=0)) if c.co_name == 'common_exit')
        ops = E.H.decode(base)
        tests = [i for i, op in enumerate(ops) if op['name'].startswith('POP_JUMP')]
        check(controls, 'common_exit', ('jump', tests[1], len(ops) - 2), 'refused')
    if MINOR in (12, 13):
        check(controls, 'with_loop')
        check(controls, 'forever_manager')
        # F1: the continue behind the with statement is recovered (R9 refused the object).
        check('py314c/fixtures/manager_latches.py', 'sequence')
    if MINOR >= 7: check(controls, 'double_negation')  # 3.6 refuses it by an older, unrelated proof
    check(controls, 'constant_line')
    if MINOR == 14:
        for name in ('discard_none', 'discard_zero'):
            check('table_history/negative/folded_statements.py', name, want='refused')
        check('open_spans/src/shared_returns.py', 'code_line')
        check('k76/fixtures/hole_closure.py', 'loop_in_handler')
        check('k76/fixtures/hole_closure.py', 'loop_in_handler', ('exc_end', 2, 1), 'refused')
        check(controls, 'maybe_bound')
        text = dict(E.functions(HERE / controls))['maybe_bound']
        base = next(c for c in E.tree(compile(text, '<r9>', 'exec', dont_inherit=True, optimize=0)) if c.co_name == 'maybe_bound')
        ops = E.H.decode(base)
        pc = next(i for i, op in enumerate(ops) if op['name'] == 'LOAD_FAST_CHECK')
        check(controls, 'maybe_bound', ('unchecked', pc), 'refused')
    for name in ('member_decision', 'identity_decision'):
        text = dict(E.functions(HERE / controls))[name]
        base = next(c for c in E.tree(compile(text, '<r9>', 'exec', dont_inherit=True, optimize=0)) if c.co_name == name)
        ops = E.decode(base) if MINOR <= 10 else E.H.decode(base)
        tests = [i for i, op in enumerate(ops) if op['name'].startswith('POP_JUMP')]
        if len(tests) != 2:
            failures.append(dict(name=name, error='two tests required'))
        else:
            check(controls, name, ('jump', tests[0], tests[1] + 1), 'refused')
    (a.work / 'summary.json').write_text(json.dumps(dict(records=records, failures=failures), indent=1) + '\n')
    for failure in failures: print('FAIL', failure)
    print('R9 3.%d: %d cases, %d failures' % (MINOR, len(records), len(failures)))
    return bool(failures)


if __name__ == '__main__':
    raise SystemExit(main())

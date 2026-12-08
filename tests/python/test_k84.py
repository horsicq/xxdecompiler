# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K84 3.6-3.8 values, tables and optimizer history: fixtures and one-fact refusals. Compile/compare only.

The fixtures under k84/sources are original sources. They are compiled, decompiled and compared,
never executed. Every hand-built edit changes one bytecode or metadata fact that CPython would
not emit for the printed source; the decompiler must refuse the edited object (or, for the
widened-chain boundary sweep, either refuse or verify it, never accept a mismatch).

Round 2: every case pins the status and the first refusal reason of every code object of its
module (k84/expected/<release>/cases.json, regenerated with --update-snapshots), so a refusal
that moves to another reason or collapses a parent fails."""
import argparse, json, re, sys
from pathlib import Path
if sys.platform == 'win32':
    import ctypes
    ctypes.windll.kernel32.SetErrorMode(0x8003)  # no crash dialogs for the driver children
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import test_k40_legacy as support


def main():
    p = argparse.ArgumentParser(); p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True); p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args(); a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]; records = []; failures = []
    pinned_path = HERE / 'k84/expected' / tag / 'cases.json'
    pinned = {} if a.update_snapshots or not pinned_path.exists() else json.loads(pinned_path.read_text())
    observed = {}

    def check(label, code, refuse=None, complete=False):
        pyc = a.work / (label + '.pyc'); output = a.work / (label + '.py')
        support.write_pyc(pyc, code); unit = support.run(a.driver, pyc, output)
        verdict = support.verdict(code, unit, output)
        row = dict(case=label, unit=unit, comparison=verdict); records.append(row)
        (a.work / 'results.json').write_text(json.dumps(records, indent=2) + '\n')
        bad = []
        if verdict['status'] not in ('verified', 'incomplete'): bad.append('comparison ' + verdict['status'])
        if unit['structured'] != sum(o['status'] == 'verified' for o in verdict['code_objects']): bad.append('unverified structured')
        if complete and not (unit['complete'] and verdict['status'] == 'verified'): bad.append('incomplete fixture')
        if refuse:
            # The edited object (by its constant path) is refused, or it is proven exactly: then the
            # edit is itself a compiler output and the printed source compiles to it.
            row['edited'] = [o['status'] for o in verdict['code_objects']
                             if re.findall(r'-> ([^:\s]+)', o['path']) == refuse]
            if row['edited'] != ['fallback'] and row['edited'] != ['verified']: bad.append('not refused')
        # Status and first refusal reason of every object of the module (comparator order).
        reasons = [o.get('reason') or '' for o in unit['code_objects']]
        objects = [[re.sub(r'co_consts\[\d+\] ', '', o['path']), o['status'], reasons[i] if i < len(reasons) else '']
                   for i, o in enumerate(verdict['code_objects'])]
        observed[label] = objects
        if not a.update_snapshots and pinned.get(label) != objects: bad.append('pinned statuses/reasons differ')
        if bad: failures.append((label, bad)); print('FAIL', label, bad, flush=True)
        return unit

    roots = {}
    for source in sorted((HERE / 'k84/sources').glob('*.py')):
        code = compile(source.read_bytes(), str(source), 'exec', dont_inherit=True, optimize=0)
        roots[source.stem] = code
        check('fixture-' + source.stem, code, complete=True)
        output = a.work / ('fixture-' + source.stem + '.py')
        snapshot = HERE / 'k84/expected' / tag / source.name
        if a.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True); snapshot.write_bytes(output.read_bytes())
        if snapshot.read_bytes() != output.read_bytes(): failures.append((str(snapshot), ['snapshot']))

    def nth(ops, name, n=0): return [i for i, r in enumerate(ops) if r[0] == name][n]

    def first(ops, *names): return next(i for i, r in enumerate(ops) if r[0] in names)

    def edit(label, root, path, change):
        """path: names from the module down to the edited object; the last one is refused."""
        chain = [root]
        for name in path: chain.append(support.child(chain[-1], name))
        body = chain[-1]; ops = support.decode(body); fields = change(ops, body)
        if fields is None: fields = dict(co_code=support.assemble(ops))
        body = support.changed(body, **fields)
        for parent, name in zip(reversed(chain[:-1]), reversed(path)):
            body = support.with_child(parent, name, body)
        check(label, body, refuse=list(path))

    def retarget(pick, delta):
        def mutate(ops, body): ops[pick(ops)][2] += delta
        return mutate

    def respell(pick, table):
        def mutate(ops, body):
            i = pick(ops); ops[i][0] = table[ops[i][0]]
        return mutate

    flip = {'POP_JUMP_IF_FALSE': 'POP_JUMP_IF_TRUE', 'POP_JUMP_IF_TRUE': 'POP_JUMP_IF_FALSE',
            'JUMP_IF_FALSE_OR_POP': 'JUMP_IF_TRUE_OR_POP', 'JUMP_IF_TRUE_OR_POP': 'JUMP_IF_FALSE_OR_POP'}
    keep = {'POP_JUMP_IF_FALSE': 'JUMP_IF_FALSE_OR_POP', 'POP_JUMP_IF_TRUE': 'JUMP_IF_TRUE_OR_POP',
            'JUMP_IF_FALSE_OR_POP': 'POP_JUMP_IF_FALSE', 'JUMP_IF_TRUE_OR_POP': 'POP_JUMP_IF_TRUE'}
    conditional = tuple(flip)

    def cond(n):
        return lambda ops: [i for i, r in enumerate(ops) if r[0] in conditional][n]

    def unused(ops, body): return dict(co_consts=body.co_consts + ('k84-unused',))

    def stack(delta): return lambda ops, body: dict(co_stacksize=body.co_stacksize + delta)

    def swapped(ops, body):
        # Table order: exchange the first two constants and their loads.
        slots = [0, 1]
        assert len(body.co_consts) >= 2, body.co_consts
        consts = list(body.co_consts); consts[slots[0]], consts[slots[1]] = consts[slots[1]], consts[slots[0]]
        for row in ops:
            if row[0] == 'LOAD_CONST' and row[1] in slots: row[1] = slots[1] if row[1] == slots[0] else slots[0]
        return dict(co_consts=tuple(consts), co_code=support.assemble(ops))

    # Value chains: jump targets, jump sense, keep-or-pop spelling and table facts of every proven chain.
    chains = roots['value_chains']
    for name in ('lookup', 'pick', 'pick_more', 'named', 'mixed', 'grouped'):
        count = sum(r[0] in conditional for r in support.decode(support.child(chains, name)))
        for n in range(count):
            edit('%s-target-%d' % (name, n), chains, [name], retarget(cond(n), 1))
            edit('%s-sense-%d' % (name, n), chains, [name], respell(cond(n), flip))
            edit('%s-keep-%d' % (name, n), chains, [name], respell(cond(n), keep))
        edit(name + '-unused', chains, [name], unused)
        edit(name + '-stack', chains, [name], stack(1))
    # Negated leaves: the jump sense carries the `not`.
    for name in ('both', 'mixed', 'grouped', 'leading'):
        edit(name + '-not-0', chains, [name], respell(cond(0), flip))
    # 3.6 keeps UNARY_NOT + POP_JUMP_IF_FALSE only for the left operand of an and/or (K66 edit
    # sweep witness: flipping the second test of `not a and b` must not print nested ifs).
    for name in ('leading', 'both', 'guarded', 'choose'):
        count = sum(r[0] in conditional for r in support.decode(support.child(chains, name)))
        for n in range(1, count):
            edit('%s-sense-%d' % (name, n), chains, [name], respell(cond(n), flip))

    # Stack-size history: the compiler's walk gives exactly one size.
    hist = roots['histories']
    for delta in (1, -1):
        if support.child(hist, 'spin').co_stacksize + delta < 1: continue
        edit('spin-stack-%+d' % delta, hist, ['spin'], stack(delta))
    edit('spin-unused', hist, ['spin'], unused)
    edit('spin-latch', hist, ['spin'], retarget(lambda ops: nth(ops, 'JUMP_ABSOLUTE', -1), 1))
    # Comprehension constant slots and order.
    for name in ('last', 'lasts'):
        edit(name + '-genexpr-unused', hist, [name, '<genexpr>'], unused)
        edit(name + '-genexpr-stack', hist, [name, '<genexpr>'], stack(1))
        edit(name + '-unused', hist, [name], unused)
    edit('last-genexpr-order', hist, ['last', '<genexpr>'], swapped)
    # The suspension's None slot: it must be the compiler's None, not another constant.
    for name in ('wait_value', 'wait_plain', 'wait_bind'):
        body = support.child(hist, name)

        def other_none(ops, body):
            i = nth(ops, 'YIELD_FROM') - 1
            assert ops[i][0] == 'LOAD_CONST' and body.co_consts[ops[i][1]] is None, ops
            ops[i][1] = len(body.co_consts)
            return dict(co_consts=body.co_consts + (None,), co_code=support.assemble(ops))
        edit(name + '-none-slot', hist, [name], other_none)
        edit(name + '-unused', hist, [name], unused)
        if body.co_consts and isinstance(body.co_consts[0], str):
            def doc_slot(ops, body):
                i = nth(ops, 'YIELD_FROM') - 1; ops[i][1] = 0
            edit(name + '-doc-slot', hist, [name], doc_slot)
        edit(name + '-stack', hist, [name], stack(1))

    # Conditional values after an unfactored statement exit.
    exits = roots['exits']
    for name in ('host', 'render'):
        count = sum(r[0] in conditional for r in support.decode(support.child(exits, name)))
        for n in range(count):
            edit('%s-target-%d' % (name, n), exits, [name], retarget(cond(n), 1))
            edit('%s-sense-%d' % (name, n), exits, [name], respell(cond(n), flip))
        edit(name + '-join', exits, [name], retarget(lambda ops: first(ops, 'JUMP_FORWARD'), 1))
        edit(name + '-exit-kind', exits, [name], lambda ops, b: ops.__setitem__(nth(ops, 'RETURN_VALUE'),
                                                                               ['POP_TOP', 0, None]))
        edit(name + '-unused', exits, [name], unused)

    # R6 edit-sweep witnesses over these fixtures (one fact each). 3.7+ fold `not <constant>`
    # and spell `()` as a constant; 3.8/3.9 spell a forward jump JUMP_FORWARD unless it is a
    # break or threaded, and turn a jump to a return into the return; a LOAD_METHOD value is
    # only its call's callee. On 3.6 the first two are real spellings and must verify.
    def constant_test(ops, body):
        assert ops[0][0] == 'LOAD_FAST', ops
        ops[0] = ['LOAD_CONST', body.co_consts.index(None), None]
    for name in ('leading', 'guarded', 'both'):
        edit(name + '-constant-test', chains, [name], constant_test)

    def empty_tuple(ops, body):
        ops[nth(ops, 'BUILD_LIST')][0] = 'BUILD_TUPLE'
    edit('lookup-empty-tuple', chains, ['lookup'], empty_tuple)
    edit('listing-empty-tuple', exits, ['listing'], empty_tuple)

    def callee_tuple(ops, body):
        i = nth(ops, 'BUILD_TUPLE'); ops[i - 1], ops[i] = ops[i], ops[i - 1]
    if any(r[0] == 'BUILD_TUPLE' for r in support.decode(support.child(hist, 'call_keywords'))):
        edit('call_keywords-tuple-callee', hist, ['call_keywords'], callee_tuple)
    for name in ('host', 'render'):
        edit(name + '-join-absolute', exits, [name], respell(lambda ops: first(ops, 'JUMP_FORWARD'),
                                                             {'JUMP_FORWARD': 'JUMP_ABSOLUTE'}))
    for name in ('choose', 'both'):
        edit(name + '-arm-absolute', chains, [name], respell(lambda ops: first(ops, 'JUMP_FORWARD'),
                                                            {'JUMP_FORWARD': 'JUMP_ABSOLUTE'}))
    for name in ('pick', 'pick_more', 'lookup'):
        edit(name + '-return-absolute', chains, [name], respell(lambda ops: first(ops, 'JUMP_IF_TRUE_OR_POP'),
                                                               {'JUMP_IF_TRUE_OR_POP': 'JUMP_ABSOLUTE'}))
    def double_yield(ops, body):
        # (yield x) as a generator expression's element: a SyntaxError from 3.8 on.
        i = nth(ops, 'YIELD_VALUE')
        for row in ops:
            if row[2] is not None and row[2] > i: row[2] += 1
        ops.insert(i + 1, ['YIELD_VALUE', 0, None])
        return dict(co_code=support.assemble(ops), co_stacksize=body.co_stacksize)
    edit('last-genexpr-yield', hist, ['last', '<genexpr>'], double_yield)
    if any(r[0] == 'LOAD_METHOD' for r in support.decode(support.child(exits, 'render'))):
        def method_attribute(ops, body):
            i = nth(ops, 'LOAD_METHOD', -1)
            assert ops[i + 2][0] == 'LOAD_ATTR', ops
            ops[i + 1], ops[i + 2] = ops[i + 2], ops[i + 1]
        edit('render-method-attribute', exits, ['render'], method_attribute)

    # Round 2 (Gemini review probes): one fact each over small original sources.
    r2 = support.module(
        'def ident_or(x, y, z):\n    if x is y or z:\n        act()\n\n'
        'def member_or(x, y, z):\n    if x in y or z:\n        act()\n\n'
        'def chain_par(a, b, x, y, d):\n    return a and b and (x or y) or d\n\n'
        'def par_chain(x, y, b, c, d):\n    return (x or y) and b and c or d\n\n'
        'def lc(xs):\n    return [None if x else 1 for x in xs]\n\n'
        'def sc(xs):\n    return {None if x else 1 for x in xs}\n\n'
        'def dc(xs):\n    return {x: None if x else 1 for x in xs}\n\n'
        'def kw(f, options):\n    return f(**options)\n\n'
        'def meth(obj, x):\n    return obj.m(x)\n\n'
        'def nn(a, b):\n    if not a and not b:\n        act()\n\n'
        'def ret(a, b):\n    if a:\n        return 1 if b else 2\n    return 3\n\n'
        'def gf(xs):\n    return list(x for x in xs if x)\n\n'
        'def entry(a, c, d, e):\n    if not a:\n        return None\n    v = c if d else e\n    return v\n')
    if sys.version_info >= (3, 5):
        r2_async = support.module('async def h(task):\n    """Doc."""\n    x = await task\n    return 1\n')

        def none_after_int(ops, body):
            consts = list(body.co_consts); i, j = consts.index(None), consts.index(1)
            consts[i], consts[j] = consts[j], consts[i]
            for row in ops:
                if row[0] == 'LOAD_CONST' and row[1] in (i, j): row[1] = j if row[1] == i else i
            return dict(co_consts=tuple(consts), co_code=support.assemble(ops))
        edit('h-none-after-int', r2_async, ['h'], none_after_int)
    for name in ('ident_or', 'member_or'):
        edit(name + '-flip', r2, [name], respell(lambda ops: first(ops, 'POP_JUMP_IF_TRUE'), flip))

    def keep_into_keep(ops, body):
        i = nth(ops, 'JUMP_IF_TRUE_OR_POP'); ops[i][2] = nth(ops, 'JUMP_IF_TRUE_OR_POP', 1)
    edit('chain_par-keep-into-keep', r2, ['chain_par'], keep_into_keep)

    def keep_into_test(ops, body):
        i = first(ops, 'POP_JUMP_IF_TRUE'); ops[i][0] = 'JUMP_IF_TRUE_OR_POP'; ops[i][2] = i + 2
    edit('par_chain-keep-into-test', r2, ['par_chain'], keep_into_test)
    for name, comp in (('lc', '<listcomp>'), ('sc', '<setcomp>'), ('dc', '<dictcomp>')):
        edit(name + '-none-order', r2, [name, comp], swapped)

    def dup_mapping(ops, body):
        i = nth(ops, 'BUILD_TUPLE'); ops[i + 1] = ['DUP_TOP', 0, None]
    edit('kw-dup-mapping', r2, ['kw'], dup_mapping)
    if any(r[0] == 'LOAD_METHOD' for r in support.decode(support.child(r2, 'meth'))):
        def dup_method(ops, body):
            i = nth(ops, 'LOAD_METHOD'); ops[i + 1] = ['DUP_TOP', 0, None]
        edit('meth-dup-method', r2, ['meth'], dup_method)

    def insert_at(ops, i, row):
        for r in ops:
            if r[2] is not None and r[2] >= i: r[2] += 1
        ops.insert(i, row)

    def extra_not(ops, body):
        insert_at(ops, first(ops, 'POP_JUMP_IF_TRUE', 'POP_JUMP_IF_FALSE'), ['UNARY_NOT', 0, None])
    edit('nn-extra-not', r2, ['nn'], extra_not)

    def jump_to_return(ops, body):
        i = nth(ops, 'RETURN_VALUE'); ops[i] = ['JUMP_ABSOLUTE', 0, nth(ops, 'RETURN_VALUE', 1)]
    edit('ret-jump-to-return', r2, ['ret'], jump_to_return)

    def filter_yield(ops, body):
        insert_at(ops, first(ops, 'POP_JUMP_IF_FALSE'), ['YIELD_VALUE', 0, None])
    edit('gf-filter-yield', r2, ['gf', '<genexpr>'], filter_yield)

    def enter_value(ops, body):
        # The early-exit test jumps into the else arm of the conditional value.
        ops[first(ops, 'POP_JUMP_IF_TRUE', 'POP_JUMP_IF_FALSE')][2] = nth(ops, 'LOAD_FAST', 3)
    edit('entry-enter-value', r2, ['entry'], enter_value)

    # A comparison followed by UNARY_NOT: the peephole pass always folds it into the
    # inverted comparison, so no source spelling exists. Both value and jump contexts.
    text = ('def member(item, group):\n    return item not in group\n\n'
            'def member_test(item, group):\n    if item not in group:\n        act()\n    after()\n\n'
            'def identity(item, other):\n    return item is not other\n')
    crafted = support.module(text)
    for name, arg in (('member', 7), ('member_test', 7), ('identity', 9)):
        def split(ops, body, arg=arg):
            # 3.9 spells the inverted tests IS_OP 1 / CONTAINS_OP 1.
            i = next(j for j, r in enumerate(ops) if (r[0] == 'COMPARE_OP' and r[1] == arg)
                     or (r[0] in ('IS_OP', 'CONTAINS_OP') and r[1] == 1))
            ops[i][1] = 0 if ops[i][0] != 'COMPARE_OP' else arg - 1
            for row in ops:
                if row[2] is not None and row[2] > i: row[2] += 1
            ops.insert(i + 1, ['UNARY_NOT', 0, None])
        edit(name + '-compare-not', crafted, [name], split)

    # The 3.6 peephole cannot widen a jump, so "(a and b) and c" and "a and b and c" compile to
    # different code once the chain end passes offset 255. Sweep the boundary: each object is
    # refused or verified, never accepted with another spelling.
    filler = ''.join('    z%d = f(p, q, r)\n' % i for i in range(30))
    forms = (('if', '    if (p > 1 and q > 2) and isj(r):\n        p = p - 1\n    return p\n'),
             ('flat', '    if p > 1 and q > 2 and isj(r):\n        p = p - 1\n    return p\n'),
             ('or', '    if (p or q) or isj(r):\n        p = p - 1\n    return p\n'),
             ('value', '    return (p and q) and isj(r)\n'),
             ('mixed', '    if (p and not q) and isj(r) or s:\n        p = p - 1\n    return p\n'),
             ('chain4', '    return p and q and r and isj(s) or t\n'))
    for lines in range(10, 24):
        for label, tail in forms:
            text = 'def wide(p, q, r, s, f, isj, t=0):\n' + ''.join(filler.splitlines(True)[:lines]) + tail
            check('widened-%s-%d' % (label, lines), support.module(text))

    if a.update_snapshots:
        pinned_path.parent.mkdir(parents=True, exist_ok=True)
        pinned_path.write_text(json.dumps(observed, indent=1, sort_keys=True) + '\n')
    elif set(pinned) != set(observed): failures.append(('cases.json', ['case set differs']))
    print(json.dumps(dict(release=tag, cases=len(records),
                          refusals=sum(r.get('edited') == ['fallback'] for r in records),
                          exact_edits=[r['case'] for r in records if r.get('edited') == ['verified']],
                          widened_verified=sum(r['case'].startswith('widened-') and r['comparison']['status'] == 'verified'
                                               for r in records))))
    assert not failures, failures


if __name__ == '__main__': main()

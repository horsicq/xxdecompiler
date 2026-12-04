# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I4 review fixes (CR8 P1, G4 #1-#3): counterexamples, compile only.

Runs under one interpreter of CPython 2.7 or 3.6-3.14. Every case is either a
compiler-produced control, which must keep its strictly verified recovery
where stated, or a hand-mutated code object the compiler cannot emit, which
must never be published as structured source: the native driver refuses the
mutated object with a named reason (or rejects the input), and every object
it does structure is verified by the strict comparator. Inputs and outputs
are compiled and compared only, never executed.
"""
from __future__ import print_function
import argparse, io, json, os, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import test_release_guards as support
V = sys.version_info[:2]
module, rebuild, replace = support.module, support.rebuild, support.replace

# Expectations: 'verified' = complete strict verification; 'safe' = any
# outcome without wrong source; 'refused' = some object falls back with a
# reason (or the input is rejected) and nothing structured mismatches.


def renamed_names(source, names):
    """Replace a module's co_names, keeping every other compiler field."""
    code = module(source)
    return replace(code, co_names=tuple(names))


def swapped_parameters(source, name, order):
    def change(code):
        names = list(code.co_varnames)
        return replace(code, co_varnames=tuple(order) + tuple(names[len(order):]))
    return rebuild(module(source), name, change)


def constant_pool(constants):
    """Module "pass" whose co_consts carries extra unused entries."""
    code = module('')
    return replace(code, co_consts=tuple(code.co_consts) + tuple(constants))


def cases():
    # G4 #1: IMPORT_NAME 'a.b' stored directly binds the top-level package.
    if V == (2, 7) or V >= (3, 6):
        for dotted in ('os.path', 'pkg.sub.leaf'):
            stem = dotted.replace('.', '_')
            yield 'import_' + stem + '_alias', renamed_names('import ' + dotted + '\n', (dotted, 'alias')), 'refused'
            yield 'import_' + stem + '_control', module('import ' + dotted + '\n'), 'verified'
            # 3.6 spells the alias with LOAD_ATTR, which has no structured recovery yet.
            yield 'import_' + stem + '_as_control', module('import ' + dotted + ' as alias\n'), \
                'safe' if V == (3, 6) else 'verified'
            yield 'import_' + stem + '_as_root_control', module('import ' + dotted + ' as ' + dotted.split('.')[0] + '\n'), 'safe'
        # An undotted import binds the module itself under any alias.
        yield 'import_plain_alias_control', module('import os as alias\nimport pkg as other\n'), 'verified'
        # The submodule protocol with a different alias of the root name.
        yield 'import_root_other_alias', renamed_names('import os.path\n', ('os.path', 'osx')), 'refused'
    if V < (3, 6):
        return
    # CR8 P1: {**m} keeps a NULL key in the value probe's cloned dictionary.
    # 3.10 to 3.13 clone the pending {**m} in the value probe and verify it.
    unpack = 'verified' if V <= (3, 13) else 'safe'
    yield 'dict_unpack_probe_control', module(
        'def f(sink, m, a, b, c, d, e):\n return sink({**m}, (a if c else b if d else e) + d)\n'), unpack
    yield 'dict_unpack_mixed_control', module(
        'def f(sink, m, a, b, c, d, e):\n return sink({1: a, **m, 2: b}, (a if c else b if d else e) + d)\n'), unpack
    yield 'dict_unpack_nested_control', module(
        'def f(sink, m, n, a, b, c, d, e):\n return sink([{**m}, {**n, 3: c}], (a if c else b if d else e) + d)\n'), unpack
    # G4 #2: annotation and keyword-only default keys in evaluation order.
    annotations = 'def f(a: A(), b: B()):\n pass\n'
    yield 'annotation_order_control', module(annotations), 'verified'
    yield 'annotation_order_swapped', swapped_parameters(annotations, 'f', ('b', 'a')), 'refused'
    kwdefaults = 'def f(*, a=A(), b=B()):\n pass\n'
    yield 'kwdefault_order_control', module(kwdefaults), 'verified'
    yield 'kwdefault_order_swapped', swapped_parameters(kwdefaults, 'f', ('b', 'a')), 'refused'
    lam = 'f = lambda *, a=A(), b=B(): 0\n'
    yield 'lambda_kwdefault_control', module(lam), 'verified'
    yield 'lambda_kwdefault_swapped', swapped_parameters(lam, '<lambda>', ('b', 'a')), 'refused'
    mixed = 'def f(a: A(), *v: V(), k: K() = KD(), j: J() = JD(), **w: W()) -> R():\n pass\n'
    yield 'signature_order_control', module(mixed), 'verified'
    # co_varnames: a, k, j, v, w (keyword-only names before the variadics).
    yield 'signature_kwonly_swapped', swapped_parameters(mixed, 'f', ('a', 'j', 'k')), 'refused'
    yield 'signature_variadic_swapped', swapped_parameters(mixed, 'f', ('a', 'k', 'j', 'w', 'v')), 'refused'
    if V >= (3, 8):
        posonly = 'def f(p: P(), /, a: A(), *v: V(), k: K() = KD(), **w: W()) -> R():\n pass\n'
        yield 'posonly_order_control', module(posonly), 'verified'
        yield 'posonly_order_swapped', swapped_parameters(posonly, 'f', ('a', 'p')), 'refused'
        yield 'posonly_pair_control', module('def f(p: P(), q: Q(), /, a: A(), b: B()):\n pass\n'), 'verified'
        yield 'posonly_pair_swapped', swapped_parameters('def f(p: P(), q: Q(), /, a: A(), b: B()):\n pass\n', 'f',
                                                         ('q', 'p')), 'refused'
    # G4 #3: equal-hash duplicate constants are bounded work.
    if (3, 6) <= V <= (3, 9):
        yield 'constants_duplicate_tuples', constant_pool(((),) * 100000), 'timed'
    if V == (3, 6):
        yield 'constants_duplicate_ints', constant_pool((7,) * 100000), 'timed'
    if (3, 7) <= V <= (3, 13):
        nans = tuple(float('nan') for _ in range(6000))
        yield 'constants_nan_budget', constant_pool(nans), 'budget'


def run_case(driver, work, name, code):
    stem = os.path.join(work, name)
    support.write_pyc(stem + '.pyc', code)
    start = time.time()
    proc = subprocess.Popen([driver, stem + '.pyc', stem + '.py'], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    out, err = proc.communicate()
    row = dict(name=name, exit=proc.returncode, seconds=round(time.time() - start, 3))
    if proc.returncode not in (0, 1, 2):
        row.update(status='crash', stderr=err.decode('utf-8', 'replace'))
    elif not out:
        row.update(status='input rejected', stderr=err.decode('utf-8', 'replace'))
    else:
        unit = json.loads(out.decode('utf-8'))
        with io.open(stem + '.unit.json', 'w', encoding='utf-8') as stream:
            stream.write(type(u'')(json.dumps(unit)))
        if unit.get('structured'):
            result = support.compare(stem + '.pyc', stem + '.py', stem + '.unit.json')
        else:
            result = dict(status='incomplete', code_objects=[])
        row.update(status=result['status'], unit=unit, comparison=result)
    return row


def problems(row, expect):
    errors = []
    status = row['status']
    if status == 'crash':
        return ['native crash']
    if status not in ('verified', 'incomplete', 'input rejected'):
        errors.append('comparison ' + status)
    unit = row.get('unit')
    if unit:
        verified = sum(1 for c in row['comparison'].get('code_objects', ()) if c['status'] == 'verified')
        if verified != unit['structured']:
            errors.append('structured object not verified')
        if any(not c['reason'] for c in unit['code_objects'] if c['outcome'] != 'structured'):
            errors.append('unnamed fallback')
    reasons = [c['reason'] for c in unit['code_objects'] if c['outcome'] != 'structured'] if unit else []
    if expect == 'verified' and status != 'verified':
        errors.append('control lost recovery')
    if expect == 'refused' and unit and not reasons:
        errors.append('mutation published without a refusal')
    if expect == 'timed' and row['seconds'] > 20:
        errors.append('constant validation too slow')
    if expect == 'budget' and unit and not any('work budget' in r for r in reasons):
        errors.append('budget exhaustion not reported')
    return errors


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True)
    p.add_argument('--work', required=True)
    p.add_argument('--observe', action='store_true')
    a = p.parse_args()
    if not os.path.isdir(a.work):
        os.makedirs(a.work)
    rows = []
    for name, code, expect in cases():
        row = run_case(a.driver, a.work, name, code)
        row['expect'] = expect
        row['errors'] = problems(row, expect)
        rows.append(row)
        sys.stdout.write('%s %s %ss %s\n' % (name, row['status'], row['seconds'], row['errors']))
        sys.stdout.flush()
    with io.open(os.path.join(a.work, 'summary.json'), 'w', encoding='utf-8') as stream:
        stream.write(type(u'')(json.dumps(dict(release=list(V), cases=rows), indent=2)))
    bad = [(r['name'], r['errors']) for r in rows if r['errors']]
    if not a.observe:
        assert not bad, bad
    return 0


if __name__ == '__main__':
    sys.exit(main())

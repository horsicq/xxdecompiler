# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only K51 admission, operand, edge, child and context counterexamples.

No input or recovered source is executed. Every structured claim is checked by
the unchanged strict comparator with an explicit unit report.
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
import test_k40_legacy as support

MINOR = sys.version_info[1]
NO_WINDOW = getattr(subprocess, 'CREATE_NO_WINDOW', 0)


def tree(code):
    yield code
    for child in code.co_consts:
        if type(child) is types.CodeType:
            yield from tree(child)


def replace_one(root, old, new):
    if root is old:
        return new
    return support.changed(root, co_consts=tuple(replace_one(c, old, new) if type(c) is types.CodeType else c
        for c in root.co_consts))


def recode(code, rows):
    """Fixed-width edits preserve the original line table and every other field."""
    raw = support.assemble(rows)
    assert len(raw) == len(code.co_code), (len(raw), len(code.co_code))
    return support.changed(code, co_code=raw)


def depths(code, rows):
    """Conservative normal-stack check for our original probes, never an oracle."""
    states, todo = {0: 0}, [0]
    while todo:
        at = todo.pop()
        name, arg, target = rows[at]
        op = opcode.opmap[name]
        if name in ('BREAK_LOOP', 'CONTINUE_LOOP', 'SETUP_EXCEPT', 'SETUP_FINALLY', 'SETUP_WITH',
                    'END_FINALLY', 'POP_EXCEPT', 'POP_FINALLY', 'CALL_FINALLY'):
            return None
        edges = []
        stop = name in ('RETURN_VALUE', 'RAISE_VARARGS')
        unconditional = name in ('JUMP_FORWARD', 'JUMP_ABSOLUTE')
        if target is not None and name != 'SETUP_LOOP':
            edges.append((target, True))
        if not stop and not unconditional and at + 1 < len(rows):
            edges.append((at + 1, False))
        for dest, jumped in edges:
            try:
                effect = dis.stack_effect(op, arg, jump=jumped) if op >= opcode.HAVE_ARGUMENT else dis.stack_effect(op, jump=jumped)
            except TypeError:
                # 3.6 lacks the per-edge argument; all our 3.6 retarget probes
                # use popping conditionals or unconditional jumps.
                if name in ('FOR_ITER', 'JUMP_IF_FALSE_OR_POP', 'JUMP_IF_TRUE_OR_POP'):
                    effect = (-1 if jumped else 1) if name == 'FOR_ITER' else (0 if jumped else -1)
                else:
                    try:
                        effect = dis.stack_effect(op, arg) if op >= opcode.HAVE_ARGUMENT else dis.stack_effect(op)
                    except ValueError:
                        return None
            except ValueError:
                return None
            height = states[at] + effect
            if height < 0 or height > code.co_stacksize or dest < 0 or dest >= len(rows):
                return None
            if dest in states:
                if states[dest] != height:
                    return None
            else:
                states[dest] = height
                todo.append(dest)
    return states


def cases():
    sources = {
        'lambda': 'value = lambda a,b,c: b if a else c\n',
        'lambda-call': 'value = lambda a,b,c: consume(b) if a else consume(c)\n',
        'lambda-compare': 'value = lambda a,b,c: b if a < c else c\n',
        'lambda-arms': 'value = lambda a,b,c: a + b if a else b + c\n',
        'lambda-false': 'value = lambda a,b: a if False else b\n',
        'lambda-closure': 'def outer(seed):\n    return lambda a,b,c: combine(b,seed) if a else combine(c,seed)\n',
        'loop': ('def f(flag,items):\n    if flag:\n        for item in items:\n'
                 '            if item:\n                return item\n    else:\n        return None\n    return flag\n'),
        'loop-prefix': ('def f(early,flag,items):\n    if early:\n        return None\n    if flag:\n'
                        '        for item in items:\n            if item:\n                return item\n'
                        '    else:\n        return None\n    return flag\n'),
    }
    if MINOR >= 7:
        sources.update({
            'chain': 'def f(a,b,c):\n    if not a < b < c:\n        use(b)\n    return a\n',
            'chain-long': 'def f(a,b,c,d):\n    if not a < b < c < d:\n        use(b)\n    return a\n',
            'chain-call': 'def f(a,b,c):\n    if not left(a) < middle(b) < right(c):\n        use(b)\n    return a\n',
            'chain-identity': 'def f(a,b,c):\n    if not a is b is c:\n        use(b)\n    return a\n',
            'chain-loop': ('def f(items,a,b,c):\n    for item in items:\n        if not a < b < c:\n'
                           '            use(item)\n    return a\n'),
        })
    for shape, source in sorted(sources.items()):
        root = support.module(source)
        body = next(c for c in tree(root) if c.co_name == ('<lambda>' if shape.startswith('lambda') else 'f'))
        yield shape + '-control', root, body.co_name, 'compiler control', True
        # Metadata and table mutations each change exactly one field.
        changes = [
            ('extra-stack', dict(co_stacksize=body.co_stacksize + 1)),
            ('unused-constant', dict(co_consts=body.co_consts + (107,))),
            ('unused-name', dict(co_names=body.co_names + ('unused_r2',))),
            ('no-optimized', dict(co_flags=body.co_flags ^ 1)),
            ('no-newlocals', dict(co_flags=body.co_flags ^ 2)),
            ('nofree-flag', dict(co_flags=body.co_flags ^ 64)),
            ('nested-flag', dict(co_flags=body.co_flags ^ 16)),
            ('generator-flag', dict(co_flags=body.co_flags | 32)),
            ('firstline', dict(co_firstlineno=body.co_firstlineno + 19)),
            ('empty-lines', dict(co_lnotab=b'')),
            ('wide-lines', dict(co_lnotab=b'\xff\x00')),
        ]
        if body.co_stacksize:
            changes.append(('short-stack', dict(co_stacksize=body.co_stacksize - 1)))
        if body.co_argcount:
            changes.append(('argument-layout', dict(co_argcount=body.co_argcount - 1)))
        if len(body.co_varnames) >= 2:
            changes.append(('parameter-names', dict(co_varnames=(body.co_varnames[1], body.co_varnames[0]) + body.co_varnames[2:])))
        if body.co_names:
            changes.append(('referenced-name', dict(co_names=tuple('r2_' + n for n in body.co_names))))
        for label, fields in changes:
            yield shape + '-' + label, replace_one(root, body, support.changed(body, **fields)), body.co_name, label, False
        if shape == 'lambda-false':
            for label, value in (('true', True), ('int-zero', 0), ('negative-zero', -0.0), ('float-zero', 0.0),
                                 ('complex-zero', 0j), ('empty-tuple', ()), ('empty-text', ''), ('empty-bytes', b''),
                                 ('nonempty-tuple', (1,)), ('int-one', 1)):
                consts = tuple(value if c is False else c for c in body.co_consts)
                yield shape + '-predicate-' + label, replace_one(root, body,
                    support.changed(body, co_consts=consts)), body.co_name, 'false literal type/value', False
        rows = support.decode(body)
        original_depths = depths(body, rows)
        for i, (name, arg, target) in enumerate(rows):
            edits = []
            if name in ('LOAD_FAST', 'STORE_FAST'):
                edits.extend(('operand-' + str(v), [name, v, target]) for v in range(len(body.co_varnames)) if v != arg)
            if name == 'LOAD_CONST':
                edits.extend(('constant-slot-' + str(v), [name, v, target]) for v, c in enumerate(body.co_consts)
                             if v != arg and type(c) is not types.CodeType)
            if name == 'COMPARE_OP':
                edits.extend(('comparison-' + str(v), [name, v, target]) for v in range(6 if MINOR == 9 else 10) if v != arg)
            if name == 'BINARY_ADD':
                edits.append(('inplace-value', ['INPLACE_ADD', 0, None]))
            if name in ('IS_OP', 'CONTAINS_OP'):
                edits.append(('comparison-flag', [name, 1 - arg, target]))
            if name == 'DUP_TOP':
                edits.extend(('middle-load-' + str(v), ['LOAD_FAST', v, None]) for v in range(len(body.co_varnames)))
            if name == 'ROT_THREE':
                edits.extend([('middle-rotation', ['ROT_TWO', 0, None]), ('middle-no-rotation', ['NOP', 0, None])])
            if name == 'POP_TOP' and shape.startswith('chain'):
                edits.extend(('cleanup-store-' + str(v), ['STORE_FAST', v, None]) for v in range(len(body.co_varnames)))
            if name in ('POP_JUMP_IF_TRUE', 'POP_JUMP_IF_FALSE'):
                edits.append(('polarity', ['POP_JUMP_IF_FALSE' if name.endswith('TRUE') else 'POP_JUMP_IF_TRUE', arg, target]))
                edits.append(('retained-value', ['JUMP_IF_TRUE_OR_POP' if name.endswith('TRUE') else 'JUMP_IF_FALSE_OR_POP', arg, target]))
            if name == 'JUMP_FORWARD':
                edits.append(('absolute-alias', ['JUMP_ABSOLUTE', arg, target]))
            if name == 'RETURN_VALUE':
                edits.append(('raise-terminal', ['RAISE_VARARGS', 1, None]))
            if name == 'LOAD_DEREF' and body.co_freevars:
                renamed = tuple('different_' + n for n in body.co_freevars)
                yield shape + '-closure-name-' + str(i), replace_one(root, body,
                    support.changed(body, co_freevars=renamed)), body.co_name, 'closure binding name', False
            if target is not None and name not in ('SETUP_LOOP', 'FOR_ITER'):
                edits.extend(('target-' + str(v), [name, arg, v]) for v in range(len(rows))
                             if v != target and (name != 'JUMP_FORWARD' or v > i))
            for label, replacement in edits:
                changed_rows = [list(row) for row in rows]
                changed_rows[i] = replacement
                valid = depths(body, changed_rows)
                # Invalid retained-value stack controls are covered by K51.
                # All additional edge changes in this gate have agreeing depths.
                if valid is None:
                    continue
                if original_depths is not None and any(i in original_depths and height != original_depths[i]
                        for i, height in valid.items()):
                    continue
                try:
                    new = recode(body, changed_rows)
                except AssertionError:
                    continue
                yield '%s-op%d-%s' % (shape, i, label), replace_one(root, body, new), body.co_name, label, False

    # Equal-valued siblings can differ in raw tables or canonical instructions.
    # Contexts exercise creation, independent children, closures, class bodies,
    # fallback parents, open ranges, retries and expression probes.
    contexts = {
        'module': '{assignment}\n',
        'function': 'def outer():\n    {assignment}\n    return pair\n',
        'closure': 'def outer(seed):\n    {assignment}\n    return pair, seed\n',
        'class': 'class Outer:\n    {assignment}\n',
        'opaque-parent': 'def outer(seed):\n    {assignment}\n    yield from seed\n',
        'protected': 'def outer():\n    try:\n        {assignment}\n    finally:\n        cleanup()\n    return pair\n',
        'open-span': 'def outer(flag):\n    {assignment}\n    if flag:\n        for item in flag:\n            use(item)\n    return pair\n',
    }
    for context, template in sorted(contexts.items()):
        for kind, a, b in (
            ('identical', 'b if a else c', 'b if a else c'),
            ('distinct', 'b if a else c', 'c if a else b'),
            ('nested', '(lambda: b) if a else c', '(lambda: b) if a else c'),
            ('false-types', 'b if False else c', 'b if 0 else c'),
            ('signed-zero', 'b if 0.0 else c', 'b if -0.0 else c'),
        ):
            assignment = 'pair = consume(\n    lambda a,b,c: ' + a + ',\n    lambda a,b,c: ' + b + ',\n)'
            root = support.module(template.format(assignment=assignment))
            yield context + '-siblings-' + kind, root, '<lambda>', 'sibling/context control', False
            lambdas = [c for c in tree(root) if c.co_name == '<lambda>' and c.co_argcount == 3]
            if len(lambdas) != 2:
                continue
            first, second = lambdas
            yield context + '-siblings-' + kind + '-same-line', replace_one(root, second,
                support.changed(second, co_firstlineno=first.co_firstlineno)), '<lambda>', 'sibling line identity', False
            yield context + '-siblings-' + kind + '-shared-object', replace_one(root, second, first), '<lambda>', 'shared code-child identity', False


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--console', action='store_true')
    p.add_argument('--observe', action='store_true')
    p.add_argument('--only', default='')
    args = p.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    records, failures = [], []
    counts = collections.Counter()
    for label, root, focus, fact, required in cases():
        if args.only and args.only not in label:
            continue
        path, out = args.work / (label + '.pyc'), args.work / (label + '.py')
        support.write_pyc(path, root)
        command = [str(args.driver), str(path)]
        command += ['--report', '--output', str(out)] if args.console else [str(out)]
        proc = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60, creationflags=NO_WINDOW)
        row = dict(case=label, fact=fact, focus=focus, native_exit=proc.returncode)
        try:
            assert proc.returncode in (0, 2), proc.stderr.decode('utf-8', 'replace')
            unit = json.loads(proc.stdout.decode('utf-8'))
            report = args.work / (label + '.unit.json')
            report.write_text(json.dumps(unit, indent=2) + '\n')
            # Use the public CLI and --unit-report, including opaque parents.
            compare = subprocess.run([sys.executable, '-I', '-B', str(HERE / 'compare_code.py'),
                '--original', str(path), '--source', str(out), '--unit-report', str(report), '--json'],
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=60, creationflags=NO_WINDOW)
            result = json.loads(compare.stdout.decode('utf-8'))
            named = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == focus]
            good = result['status'] in ('verified', 'incomplete') and unit['structured'] == sum(
                o['status'] == 'verified' for o in result['code_objects'])
            # Unsupported lexical flags cannot be reproduced by an opaque
            # source wrapper. As in the R5 flag matrix, an explicit refusal
            # of every object makes no structured equality claim.
            if not unit['structured'] and not unit['complete'] and not unit['failed']:
                good = result['status'] in ('verified', 'incomplete', 'mismatch') and not any(
                    o['status'] == 'verified' for o in result['code_objects']) and all(
                    o['outcome'] == 'fallback' and o['reason'] for o in unit['code_objects'])
            if required:
                good = good and unit['complete'] and result['status'] == 'verified'
            row.update(unit=unit, comparison=result, result=('MISMATCH' if not good else
                'structured-and-matching' if named and all(o['outcome'] == 'structured' for o in named) else 'refused'))
        except Exception as exc:
            row.update(result='ERROR', error=repr(exc))
        records.append(row)
        counts[row['result']] += 1
        if row['result'] in ('MISMATCH', 'ERROR'):
            failures.append(label)
            print(label, row['result'], flush=True)
        if len(records) % 25 == 0 or row['result'] in ('MISMATCH', 'ERROR'):
            (args.work / 'results.json').write_text(json.dumps(dict(release='py3' + str(MINOR), counts=counts,
                cases=records, failures=failures), indent=2) + '\n')
    (args.work / 'results.json').write_text(json.dumps(dict(release='py3' + str(MINOR), counts=counts,
        cases=records, failures=failures), indent=2) + '\n')
    print(json.dumps(dict(release='py3' + str(MINOR), counts=counts, failures=failures)), flush=True)
    raise SystemExit(bool(failures) and not args.observe)


if __name__ == '__main__':
    main()

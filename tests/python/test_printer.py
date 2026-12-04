# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Independent deterministic AST properties and compile-only return probes."""
import argparse
import ast
import importlib.util
import json
import marshal
from pathlib import Path
import random
import subprocess
import sys
import warnings

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle

BIN = ['+', '&', '//', '<<', '@', '*', '%', '|', '**', '>>', '-', '/', '^']
LITERALS = ['None', '-1', '1.25', '-0.0', "'text'", "b'bytes'", '(1,)', '-0x10000000000000000000000000', '(1.0+2.0j)', "('key',)"]

def node(token, source, *children):
    return (' '.join([token] + [c[0] for c in children]), source)

def generated(rng, depth):
    if not depth or rng.randrange(5) == 0:
        return leaf(rng)
    children = [generated(rng, depth - 1) for _ in range(3)]
    a, b, c = children
    choice = rng.randrange(13)
    if choice == 0:
        op = rng.randrange(len(BIN)); return node('b:' + str(op), '(%s %s %s)' % (a[1], BIN[op], b[1]), a, b)
    if choice == 1:
        op = rng.choice(['-', '+', '~', 'not']); return node('u:' + op, '(%s %s)' % (op, a[1]), a)
    if choice == 2:
        op = rng.choice(['<', '==', '!=', 'in', 'is']); return node('c:' + op, '(%s %s %s)' % (a[1], op, b[1]), a, b)
    if choice == 3:
        op = rng.choice(['and', 'or']); return node('o:' + op, '(%s %s %s)' % (a[1], op, b[1]), a, b)
    if choice == 4: return node('q', '(%s if %s else %s)' % (b[1], a[1], c[1]), a, b, c)
    if choice == 5: return node('a:real', '(%s).real' % a[1], a)
    if choice == 6: return node('s', '(%s)[%s]' % (a[1], b[1]), a, b)
    if choice == 7: return node('f:2', '(%s)(%s, %s)' % (a[1], b[1], c[1]), a, b, c)
    if choice == 8: return node('t:2', '(%s, %s)' % (a[1], b[1]), a, b)
    if choice == 9: return node('l:2', '[%s, %s]' % (a[1], b[1]), a, b)
    if choice == 10: return node('d:2', '{%s: %s}' % (a[1], b[1]), a, b)
    if choice == 11: return node('w', '(target := %s)' % a[1], node('n:target', 'target'), a)
    return node('K', 'f(key=%s)' % a[1], node('n:f', 'f'), a)

def leaf(rng):
    name = rng.choice('abcxyz')
    return node('n:' + name, name)

def syntax(source):
    tree = ast.parse(source)
    compile(tree, '<printer-property>', 'exec', dont_inherit=True)
    return ast.dump(tree, include_attributes=False)

def main():
    warnings.simplefilter('ignore', SyntaxWarning)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--printer', type=Path, required=True)
    parser.add_argument('--driver', type=Path)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--unit-only', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    data = args.work / 'literals.pyc'
    code = compile('literals = (' + ', '.join(LITERALS) + ")\nname = '<lambda>'\n", '<printer-literals>', 'exec', dont_inherit=True)
    data.write_bytes(importlib.util.MAGIC_NUMBER + b'\0' * 12 + marshal.dumps(code))
    unit = subprocess.run([str(args.printer), '--unit', str(data)], capture_output=True, text=True, timeout=30)
    if unit.returncode: raise AssertionError(unit.stdout + unit.stderr)
    print(unit.stdout.strip())
    if args.unit_only: return 0
    rng = random.Random(0x4B335052)
    cases = [generated(rng, rng.randrange(1, 5)) for _ in range(2500)]
    # Independent grammar cases, including contexts not available from recovery.
    cases += [('L n:a', '(lambda: a)'), ('f:1 L n:a n:b', '(lambda: a)(b)'),
              ('f:1 n:f G n:x n:values', 'f(x for x in values)'),
              ('f:2 n:f G n:x n:values n:a', 'f((x for x in values), a)'),
              ('f:1 n:f r q n:b n:a n:c', 'f(*(a if b else c))'),
              ('f:1 n:f R o:or n:a n:b', 'f(**(a or b))'),
              ('s n:a v:7 n:b n:c n:d', 'a[b:c:d]'),
              ('F L n:a', "f'''{(lambda: a)}'''"),
              ('F w n:a n:b', "f'''{(a := b)}'''"),
              ('F d:2 n:a n:b', "f'''{({a: b})}'''"),
              ('F:2 n:a', "f'''{a!r}'''"),
              ('T n:a F n:b', "f'''{a:{b}}'''"),
              ('J:2 k:4 F n:a', "f'''text{a}'''"),
              ('D o:or n:a n:b', '{**(a or b)}'),
              ('f:1 n:f R D q n:b n:a n:c', 'f(**(a if b else c))'),
              ('d:2 L n:a n:b', '{(lambda: a): b}'),
              ('h:2 c:< n:a n:b c:< n:b n:c', 'a < b < c')]
    # Literal spellings are parsed independently from the C literal printer.
    cases += [('a:real k:%d' % i, '(%s).real' % value) for i, value in enumerate(LITERALS[:9])]
    cases += [('b:8 k:1 n:x', '(-1) ** x'), ('b:8 i:2 k:1', '2 ** -1')]
    contexts = [lambda e: 'value = %s\n' % e,
                lambda e: 'if %s:\n pass\n' % e,
                lambda e: 'while %s:\n pass\n' % e,
                lambda e: 'def f():\n return %s\n' % e,
                lambda e: 'for item in %s:\n pass\n' % e,
                lambda e: 'with %s as item:\n pass\n' % e,
                lambda e: 'assert %s\n' % e,
                lambda e: 'value += %s\n' % e,
                lambda e: 'value: %s\n' % e,
                lambda e: 'def f() -> %s:\n pass\n' % e,
                lambda e: '@%s\ndef f():\n pass\n' % e,
                lambda e: 'def f(value=%s):\n pass\n' % e,
                lambda e: 'class C(%s):\n pass\n' % e]
    special = [('y:1 n:a', '(yield a)', 'def f():\n value = %s\n'),
               ('Y n:a', '(yield from a)', 'def f():\n value = %s\n'),
               ('b:0 y:1 n:a n:b', '(yield a) + b', 'def f():\n value = %s\n'),
               ('A f:0 n:f', 'await f()', 'async def f():\n value = %s\n'),
               ('b:8 A n:a n:b', '(await a) ** b', 'async def f():\n value = %s\n'),
               ('A b:8 n:a n:b', 'await (a ** b)', 'async def f():\n value = %s\n'),
               ('a:real A n:a', '(await a).real', 'async def f():\n value = %s\n'),
               ('t:2 n:a s n:b n:c', '(a, b[c])', 'del %s\n'),
               ('a:real n:a', 'a.real', '%s += b\n'),
               ('a:real n:a', 'a.real', '%s: b\n'),
               ('t:2 n:a n:b', '(a, b)', 'with guard as %s:\n pass\n')]
    batch = subprocess.run([str(args.printer), '--batch', str(data)],
                           input='\n'.join(c[0] for c in cases + special) + '\n',
                           capture_output=True, text=True, timeout=90)
    if batch.returncode: raise AssertionError(batch.stderr)
    printed = batch.stdout.splitlines()
    if len(printed) != len(cases) + len(special): raise AssertionError('missing printed trees')
    checks = 0
    for index, ((wire, source), actual) in enumerate(zip(cases, printed)):
        for context in contexts if index >= 2500 else [contexts[index % len(contexts)]]:
            try:
                assert syntax(context(source)) == syntax(context(actual))
            except (AssertionError, SyntaxError) as exc:
                raise AssertionError((index, wire, context(source), context(actual))) from exc
            checks += 1
    for (wire, source, context), actual in zip(special, printed[len(cases):]):
        assert syntax(context % source) == syntax(context % actual), (wire, source, actual)
        checks += 1
    # Native statement contexts, return elision and compiler history use the
    # strict oracle as well as the direct tree properties above.
    probes = ['def f(x):\n x()\n', 'def f(x):\n return None\n',
              'def f(x,y,z):\n if x:\n  if y:\n   z()\n',
              'def f(x,y,z):\n if x and y:\n  z()\n  return None\n return None\n',
              'def f(x):\n if x:\n  return None\n return None\n',
              'def f(x):\n if x:\n  x()\n return None\n',
              'def f(x):\n if x:\n  x()\n  return None\n x()\n',
              'def f(x):\n yield x\n return None\n',
              'async def f(x):\n await x\n return None\n',
              'def f(x):\n for a in x:\n  if a:\n   return None\n return None\n',
              'def f(x):\n try:\n  x()\n except:\n  x()\n return None\n',
              'def f(a,b,c):\n x,y = a,b\n del x,y\n assert (a,b)\n x: (a if b else c)\n x += (a,b)\n return a,b\n']
    verified = partial = 0
    if args.driver:
        for index, source in enumerate(probes):
            pyc = args.work / ('return-%d.pyc' % index); out = pyc.with_suffix('.py')
            original = compile(source, '<return-probe>', 'exec', dont_inherit=True)
            pyc.write_bytes(importlib.util.MAGIC_NUMBER + b'\0' * 12 + marshal.dumps(original))
            proc = subprocess.run([str(args.driver), str(pyc), str(out)], capture_output=True, text=True, timeout=30)
            unit = json.loads(proc.stdout)
            compared = oracle.compare_paths(pyc, out, unit=unit)
            # K42 recovers the nested terminal test on 3.10/3.11 as well (implicit exit copies).
            unsupported = False
            expected = 'incomplete' if unsupported else 'verified'
            if proc.returncode != (2 if unsupported else 0) or compared['status'] != expected:
                raise AssertionError((index, proc.stdout, compared))
            partial += unsupported
            verified += not unsupported
    report = {'seed': '0x4B335052', 'trees': len(cases) + len(special), 'ast_checks': checks,
              'return_and_statement_probes': verified, 'partial_probes': partial, 'interpreter': oracle.fingerprint()}
    (args.work / 'printer-report.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(report))
    return 0

if __name__ == '__main__': sys.exit(main())

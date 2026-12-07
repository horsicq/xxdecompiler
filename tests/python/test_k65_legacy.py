# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K65: 3.6-3.9 unprotected recovery. Compile only; nothing is executed or imported.

Fixtures under k65/sources cover opaque-parent comprehensions (list, set, dict,
nested, attribute and keyword calls), nested comprehension qualified names,
three-value assignment rotations and docstrings of protected module/class
bodies. Each hand-built counterexample changes one checked fact of a compiler
form and must be refused, while the unchanged form next to it is recovered.
"""
import argparse
import json
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_k40_legacy as support

HERE = Path(__file__).resolve().parent
MINOR = sys.version_info[1]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--no-snapshots', action='store_true')
    parser.add_argument('--update-snapshots', action='store_true', help='write the k65 fixture snapshots (I12)')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    rows = []

    def check(label, root, children=(), refused=(), complete=False, reason=None, opaque=()):
        pyc, output = args.work / (label + '.pyc'), args.work / (label + '.py')
        support.write_pyc(pyc, root)
        unit = support.run(args.driver, pyc, output)
        try:
            result = support.verdict(root, unit, output)
        except SyntaxError as exc:
            result = dict(status='does_not_compile', reason=str(exc), code_objects=[])
        row = dict(case=label, unit=unit, comparison=result)
        rows.append(row)
        (args.work / 'results.json').write_text(json.dumps(rows, indent=2) + '\n')
        # The strict comparator decides: every structured object verifies.
        assert result['status'] in ('verified', 'incomplete'), row
        assert sum(o['status'] == 'verified' for o in result['code_objects']) == unit['structured'], row
        for name in children:
            matches = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == name]
            assert matches and all(o['outcome'] == 'structured' for o in matches), (label, name, row)
        for name in refused:
            matches = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == name]
            assert matches and all(o['outcome'] in ('fallback', 'failed') and o['reason'] for o in matches), (label, name, row)
            if reason:
                assert any(reason in o['reason'] for o in matches), (label, reason, row)
        # I12: an opaque-parent case must keep its parent a fallback.
        for name in opaque:
            matches = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == name]
            assert matches and all(o['outcome'] in ('fallback', 'failed') for o in matches), (label, name, row)
        if complete:
            assert unit['complete'] and result['status'] == 'verified', row
        return output

    # ---- fixtures with compiler-specific snapshots ----
    for path in sorted((HERE / 'k65/sources').glob('*.py')) + sorted((HERE / 'k65/opaque_pending').glob('*.py')):
        root = compile(path.read_bytes(), str(path), 'exec', dont_inherit=True, optimize=0)
        opaque_stems = ('opaque_comprehensions', 'opaque_pending_comprehensions')
        children = ('<listcomp>', '<setcomp>', '<dictcomp>') if path.stem in opaque_stems else ()
        # I12: the pending fixture keeps both parents fallbacks (pending exit changed in the finally suite).
        opaque = ('drive_parts', 'keyword_parts') if path.stem == 'opaque_pending_comprehensions' else ()
        output = check(path.stem, root, children=children, complete=path.stem not in opaque_stems, opaque=opaque)
        snapshot = HERE / 'k65/expected' / tag / path.name
        if args.update_snapshots:
            snapshot.parent.mkdir(parents=True, exist_ok=True)
            snapshot.write_bytes(output.read_bytes())
        if not args.no_snapshots:
            assert output.read_bytes() == snapshot.read_bytes(), (tag, path)

    # ---- opaque-parent comprehension creation sites ----
    opaque = support.module('def outer(items, sep):\n'
                            '    found = [item.strip(sep) for item in items if item]\n'
                            '    try:\n        yield found\n    finally:\n        if sep:\n            return\n')
    parent = support.child(opaque, 'outer')
    comp = support.child(parent, '<listcomp>')
    check('comp-control', opaque, children=('<listcomp>',), opaque=('outer',))
    for label in ('qualname', 'locals-qualname', 'defaults-flag', 'closure-tuple-short', 'interior-entry'):
        changed = support.decode(parent)
        make = next(i for i, r in enumerate(changed) if r[0] == 'MAKE_FUNCTION')
        extra = {}
        if label == 'qualname':
            changed[make - 1][1] = len(parent.co_consts)
            extra['co_consts'] = parent.co_consts + ('outer.<locals>.<other>',)
        elif label == 'locals-qualname':
            changed[make - 1][1] = len(parent.co_consts)
            extra['co_consts'] = parent.co_consts + ('outer.<locals>.<listcomp>.<locals>',)
        elif label == 'defaults-flag':
            changed[make][1] |= 1
        elif label == 'closure-tuple-short':
            build = next(i for i in range(make, -1, -1) if changed[i][0] == 'BUILD_TUPLE')
            changed[build][1] -= 1
        else:
            # An alternate entry straight into MAKE_FUNCTION.
            for r in changed:
                if r[2] is not None:
                    r[2] += 2
            changed[:0] = [['LOAD_FAST', 0, None], ['POP_JUMP_IF_TRUE', 0, make + 2]]
        edited = support.recode(parent, changed, **extra)
        check('comp-site-' + label, support.with_child(opaque, 'outer', edited), refused=('<listcomp>',), opaque=('outer',))
    for label, fields in (
            ('extra-stack', dict(co_stacksize=comp.co_stacksize + 1)),
            ('unused-constant', dict(co_consts=comp.co_consts + ('unused',))),
            ('input-name', dict(co_varnames=('_0',) + comp.co_varnames[1:])),
            ('generator-flag', dict(co_flags=comp.co_flags | 0x20))):
        edited = support.with_child(parent, '<listcomp>', support.changed(comp, **fields))
        check('comp-child-' + label, support.with_child(opaque, 'outer', edited), refused=('<listcomp>',), opaque=('outer',))

    # Nested comprehension below a structured parent: CPython adds no
    # ".<locals>" below a comprehension scope.
    nested = support.module('def grid(rows):\n    return [[cell for cell in row if cell] for row in rows]\n')
    grid = support.child(nested, 'grid')
    outer_comp = support.child(grid, '<listcomp>')
    check('nested-control', nested, complete=True)
    changed = support.decode(outer_comp)
    make = next(i for i, r in enumerate(changed) if r[0] == 'MAKE_FUNCTION')
    edited = support.recode(outer_comp, changed[:make - 1] + [['LOAD_CONST', len(outer_comp.co_consts), None]] + changed[make:],
                            co_consts=outer_comp.co_consts + ('grid.<locals>.<listcomp>.<locals>.<listcomp>',))
    check('nested-locals-qualname', support.with_child(nested, 'grid', support.with_child(grid, '<listcomp>', edited)),
          refused=('grid',))

    # ---- three-value rotation ----
    rotation = support.module('def swap(a, b, c):\n    x, y, z = a, b, c\n    return x, y, z\n')
    swap = support.child(rotation, 'swap')
    check('rotation-control', rotation, complete=True)
    original = support.decode(swap)
    rot3 = next(i for i, r in enumerate(original) if r[0] == 'ROT_THREE')
    assert original[rot3 + 1][0] == 'ROT_TWO', original
    for label in ('second-rotation-nop', 'second-rotation-three', 'store-order'):
        changed = [list(r) for r in original]
        if label == 'second-rotation-nop':
            changed[rot3 + 1] = ['NOP', 0, None]
        elif label == 'second-rotation-three':
            changed[rot3 + 1] = ['ROT_THREE', 0, None]
        else:
            changed[rot3 + 2][1], changed[rot3 + 3][1] = changed[rot3 + 3][1], changed[rot3 + 2][1]
        edited = support.recode(swap, changed)
        # Swapped stores keep valid bytecode, but slot 4 is then first used
        # before slot 3: no compiler allocates co_varnames that way.
        check('rotation-' + label, support.with_child(rotation, 'swap', edited), refused=('swap',),
              reason='first-use table order' if label == 'store-order' else None)
    pair = support.module('def pair(a, b):\n    x, y = a, b\n    return x, y\n')
    pair_code = support.child(pair, 'pair')
    check('pair-control', pair, complete=True)
    changed = support.decode(pair_code)
    store = next(i for i, r in enumerate(changed) if r[0] == 'STORE_FAST')
    changed[store][1], changed[store + 1][1] = changed[store + 1][1], changed[store][1]
    check('pair-store-order', support.with_child(pair, 'pair', support.recode(pair_code, changed)), refused=('pair',),
          reason='first-use table order')
    for count in (2, 3):
        names = ['x', 'y', 'z'][:count]
        values = ', '.join(str(i + 1) for i in range(count))
        constants = support.module('def fold():\n    %s = [%s]\n    return x\n' % (', '.join(names), values))
        fold = support.child(constants, 'fold')
        if MINOR == 6:
            # 3.6 rotates a list display too; a tuple spelling would fold.
            check('rotation-constants-%d' % count, constants, refused=('fold',),
                  reason='rotation of constants has no unfolded display spelling')
        else:
            # 3.7+ keeps BUILD_LIST/UNPACK_SEQUENCE; hand-build the rotation.
            assert fold.co_consts[0] is None, fold.co_consts
            loads = [['LOAD_CONST', 1 + i, None] for i in range(count)]
            body = loads + ([['ROT_THREE', 0, None]] if count == 3 else []) + [['ROT_TWO', 0, None]]
            stores = [r for r in support.decode(fold) if r[0] == 'STORE_FAST']
            tail = [r for r in support.decode(fold) if r[0] in ('LOAD_FAST', 'RETURN_VALUE')]
            edited = support.recode(fold, body + stores + tail, co_stacksize=count,
                                    co_consts=(None,) + tuple(range(11, 11 + count)))
            check('rotation-constants-%d' % count, support.with_child(constants, 'fold', edited), refused=('fold',),
                  reason='rotation of constants has no unfolded display spelling')
    # 3.6/3.7 peephole jumps cannot widen: a rotation body whose conditional
    # jump target needs a wider EXTENDED_ARG than its own offset is withheld.
    wide = support.module('def wide(a, b, c, g):\n    x, y, z = a, b, c\n    if g:\n' +
                          ''.join('        g.append(x + %d)\n' % i for i in range(48)) + '    return y\n')
    check('rotation-widening', wide, refused=('wide',) if MINOR <= 7 else (),
          children=('wide',) if MINOR >= 8 else ())

    # ---- protected docstrings ----
    doc = support.module('"""Text."""\ntry:\n    import fast\nexcept ImportError:\n    fast = None\n')
    check('docstring-control', doc, complete=True)
    original = support.decode(doc)
    assert original[0][0] == 'LOAD_CONST' and original[1][0] == 'STORE_NAME', original
    # A dropped constant statement inside the protected body still refuses.
    setup = next(i for i, r in enumerate(original) if r[0] == 'SETUP_EXCEPT' or r[0] == 'SETUP_FINALLY')
    changed = [list(r) for r in original]
    changed.insert(setup + 1, ['LOAD_CONST', original[0][1], None])
    changed.insert(setup + 2, ['POP_TOP', 0, None])
    for r in changed:
        if r[2] is not None and r[2] > setup:
            r[2] += 2
    edited = support.recode(doc, changed)
    check('docstring-protected-expression', edited, refused=('<module>',))
    # A leading __doc__ store whose constant is not the printed string.
    changed = [list(r) for r in original]
    changed[0][1] = len(doc.co_consts)
    edited = support.recode(doc, changed, co_consts=doc.co_consts + (7,))
    check('docstring-not-string', edited, refused=('<module>',))
    # The compilers drop a constant expression statement; a hand-built one in
    # a plain body has no statement spelling.
    plain = support.module('def f(a):\n    g(a)\n    return a\n')
    body = support.child(plain, 'f')
    check('constant-statement-control', plain, complete=True)
    changed = support.decode(body)
    at = next(i for i, r in enumerate(changed) if r[0] == 'POP_TOP') + 1
    changed[at:at] = [['LOAD_CONST', len(body.co_consts), None], ['POP_TOP', 0, None]]
    check('constant-statement', support.with_child(plain, 'f', support.recode(body, changed, co_consts=body.co_consts + ('text',))),
          refused=('f',), reason='constant expression statement has no compiler statement spelling')
    print(json.dumps(dict(release=tag, cases=len(rows), zero_mismatches=True)))


if __name__ == '__main__':
    main()

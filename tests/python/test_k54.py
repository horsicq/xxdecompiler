# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only 3.14 annotation attachment and child-order proofs."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import sysconfig
import types
sys.path.insert(0, str(Path(__file__).parent))
import compare_code as oracle
import test_314_round2 as h


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--refresh', action='store_true')
    p.add_argument('--baseline', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    root = Path(__file__).parent/'k54'
    rows = []

    def run(name, payload):
        pyc, source = a.work/(name+'.pyc'), a.work/(name+'.py')
        pyc.write_bytes(payload)
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(source)], capture_output=True,
                              timeout=60, creationflags=subprocess.CREATE_NO_WINDOW)
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        result = oracle.compare_paths(pyc, source, unit=unit)
        (a.work/(name+'.unit.json')).write_text(json.dumps(unit, indent=2)+'\n')
        (a.work/(name+'.compare.json')).write_text(json.dumps(result, indent=2)+'\n')
        assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
        assert unit['structured'] == sum(o['status'] == 'verified' for o in result['code_objects']), (name, unit, result)
        rows.append(dict(name=name, complete=unit['complete'], structured=unit['structured'], result=result))
        return unit

    for path in sorted((root/'fixtures').glob('*.py')):
        code = compile(path.read_bytes(), path.name, 'exec', dont_inherit=True)
        unit = run(path.stem, h.pyc_bytes(code))
        if a.baseline:
            continue
        helpers = [o for o in unit['code_objects'] if o['qualified_name'].endswith('__annotate__')]
        if path.stem.startswith('flow_'):
            assert unit['complete'], (path.name, unit)
        elif path.stem == 'detached_calls':
            assert unit['structured'] == 3 and unit['fallback'] == 1, unit
        else:
            assert helpers and all(o['outcome'] == 'structured' for o in helpers), (path.name, unit)
        if path.stem == 'future_annotations':
            assert unit['complete'], unit
        if path.stem == 'import_context':
            assert unit['code_objects'][0]['outcome'] == 'structured', unit
            assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'factory.<locals>.Renderer')['outcome'] == 'fallback', unit
        expected = root/'expected'/path.name
        if a.refresh:
            expected.parent.mkdir(parents=True, exist_ok=True)
            expected.write_bytes((a.work/path.name).read_bytes())
        else:
            assert expected.read_bytes() == (a.work/path.name).read_bytes(), path.name

    if not a.baseline:
        text = (root/'fixtures/detached_order.py').read_text()
        code = compile(text, 'counter.py', 'exec', dont_inherit=True)
        ann = h.find(code, '__annotate__')
        assert ann is not None
        jump = h.nth(ann, 'POP_JUMP_IF_FALSE')
        marker = h.nth(ann, 'NOT_TAKEN')
        compare = h.nth(ann, 'COMPARE_OP')
        load = h.nth(ann, 'LOAD_FAST_BORROW')
        cases = [
            ('annotation_format_polarity', [(compare.offset, None, 4)]),
            ('annotation_marker', [(marker.offset, h.OP['NOP'], 0)]),
            ('annotation_guard_target', [(jump.offset, None, 1)]),
            ('annotation_guard_borrow', [(load.offset, h.OP['LOAD_FAST'], None)]),
        ]
        for name, edits in cases:
            unit = run(name, h.apply(h.pyc_bytes(code), h.patch(ann, edits)))
            assert unit['code_objects'][2]['outcome'] == 'fallback', (name, unit)
        attach = h.nth(code, 'SET_FUNCTION_ATTRIBUTE', arg=16)
        unit = run('annotation_attachment_kind', h.apply(h.pyc_bytes(code), h.patch(code, [(attach.offset, None, 4)])))
        assert unit['code_objects'][2]['outcome'] == 'fallback', unit

        future = compile((root/'fixtures/future_annotations.py').read_bytes(), 'future.py', 'exec', dont_inherit=True)
        unit = run('future_annotation_text', h.apply(h.pyc_bytes(future), h.bytes_patch(b'list[int]', b'bad![int]')))
        assert any(o['qualified_name'] == '__annotate__' and o['outcome'] == 'fallback' for o in unit['code_objects']), unit

        def all_codes(code):
            yield code
            for value in code.co_consts:
                if type(value) is types.CodeType:
                    yield from all_codes(value)

        klass = compile((root/'fixtures/detached_class.py').read_bytes(), 'class.py', 'exec', dont_inherit=True)
        # The class helper follows its method-signature helper in co_consts.
        helper = [c for c in all_codes(klass) if c.co_name == '__annotate__' and c.co_freevars == ('__classdict__',)][-1]
        load = h.nth(helper, 'LOAD_FAST_BORROW')
        unit = run('class_annotation_borrow', h.apply(h.pyc_bytes(klass), h.patch(helper, [(load.offset, h.OP['LOAD_FAST'], None)])))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'Record')['outcome'] == 'fallback', unit

        # Delete the closure-copy word rather than replacing it with a NOP,
        # and retain a valid no-location table of exactly the new code length.
        # The shared admission must see an otherwise well-formed helper.
        copy = h.nth(helper, 'COPY_FREE_VARS')
        assert copy.offset == 0
        payload = h.pyc_bytes(klass)
        at = payload.index(helper.co_code)
        assert payload.count(helper.co_code) == 1
        assert int.from_bytes(payload[at-4:at], 'little') == len(helper.co_code)
        payload = (payload[:at-4] + (len(helper.co_code)-2).to_bytes(4, 'little')
                   + helper.co_code[2:] + payload[at+len(helper.co_code):])
        old = len(helper.co_linetable).to_bytes(4, 'little') + helper.co_linetable
        assert payload.count(old) == 1
        units = (len(helper.co_code)-2)//2
        table = bytes(0xf8 | min(7, units-j-1) for j in range(0, units, 8))
        payload = payload.replace(old, len(table).to_bytes(4, 'little') + table)
        unit = run('class_annotation_missing_closure_copy', payload)
        assert not unit['failed'], unit
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'Record')['outcome'] == 'fallback', unit

        values = compile((root/'fixtures/flow_values.py').read_bytes(), 'values.py', 'exec', dont_inherit=True)
        target = h.find(values, 'call_value')
        load = h.nth(target, 'LOAD_FAST')
        unit = run('conditional_join_borrow', h.apply(h.pyc_bytes(values), h.patch(target, [(load.offset, h.OP['LOAD_FAST_BORROW'], None)])))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'call_value')['outcome'] == 'fallback', unit

        identity = compile('def changed(a, b, left, right):\n return apply(left if a is b else right)\n',
                           'identity.py', 'exec', dont_inherit=True)
        target = h.find(identity, 'changed')
        test = h.nth(target, 'POP_JUMP_IF_FALSE')
        unit = run('conditional_identity_polarity', h.apply(h.pyc_bytes(identity), h.patch(target, [(test.offset, h.OP['POP_JUMP_IF_TRUE'], None)])))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'changed')['outcome'] == 'fallback', unit

        positive = compile((root/'fixtures/flow_positive.py').read_bytes(), 'positive.py', 'exec', dont_inherit=True)
        for name in ('identity', 'assertion', 'negated'):
            target = h.find(positive, name)
            test = h.nth(target, 'POP_JUMP_IF_FALSE')
            unit = run('truth_'+name, h.apply(h.pyc_bytes(positive), h.patch(target, [(test.offset, h.OP['POP_JUMP_IF_NONE'], None)])))
            assert next(o for o in unit['code_objects'] if o['qualified_name'] == name)['outcome'] == 'fallback', unit

        loops = compile((root/'fixtures/flow_while.py').read_bytes(), 'loops.py', 'exec', dont_inherit=True)
        target = h.find(loops, 'disjunction')
        jump = h.nth(target, 'JUMP_BACKWARD')
        assert target.co_code[jump.offset+2] == h.OP['CACHE']
        unit = run('while_uninterruptible', h.apply(h.pyc_bytes(loops), h.patch(target,
            [(jump.offset, h.OP['JUMP_BACKWARD_NO_INTERRUPT'], jump.arg-1), (jump.offset+2, h.OP['NOP'], 0)])))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'disjunction')['outcome'] == 'fallback', unit

        lines = compile((root/'fixtures/flow_lines.py').read_bytes(), 'lines.py', 'exec', dont_inherit=True)
        target = h.find(lines, 'multiline')
        load = h.nth(target, 'LOAD_FAST')
        unit = run('multiline_live_prefix', h.apply(h.pyc_bytes(lines), h.patch(target, [(load.offset, h.OP['LOAD_FAST_BORROW'], None)])))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'multiline')['outcome'] == 'fallback', unit

        text = ('def outer(kind, other):\n retained = (1 << 64) + 1\n def keep():\n  return other\n'
                ' def chosen(value: kind) -> kind:\n  return value\n return keep, chosen\n')
        closure = compile(text, 'closure.py', 'exec', dont_inherit=True)
        unit = run('annotation_closure_control', h.pyc_bytes(closure))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'outer.<locals>.__annotate__')['outcome'] == 'structured', unit
        parent = h.find(closure, 'outer')
        load = h.nth(parent, 'LOAD_FAST_BORROW', arg=0)
        unit = run('annotation_closure_cell', h.apply(h.pyc_bytes(closure), h.patch(parent, [(load.offset, None, 1)])))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'outer.<locals>.__annotate__')['outcome'] == 'fallback', unit

        # A newly structured module must preserve the real import context of
        # this previously verified detached body. Compile the file as data.
        path = Path(sysconfig.get_path('stdlib'))/'_pyrepl/_threading_handler.py'
        unit = run('rollback_stdlib', h.pyc_bytes(compile(path.read_bytes(), path.name, 'exec', dont_inherit=True)))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] ==
                    'install_threading_hook.<locals>.ExceptHookHandler.exception')['outcome'] == 'structured', unit

        imports = compile((root/'fixtures/import_context.py').read_bytes(), 'imports.py', 'exec', dont_inherit=True)
        store = next(i for i in h.instructions(imports) if i.opname == 'STORE_NAME' and i.argval == 'codec')
        unit = run('live_import_binding', h.apply(h.pyc_bytes(imports), h.patch(imports,
                   [(store.offset, None, imports.co_names.index('factory'))])))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'factory.<locals>.Renderer.emit')['outcome'] == 'fallback', unit

        prefix = compile('RETAINED = (1 << 64) + 1\ndef prefix(value):\n "A retained anchor."\n'
                         ' apply(value, ("A retained anchor." and namespace.work)(value))\n',
                         'prefix.py', 'exec', dont_inherit=True)
        target = h.find(prefix, 'prefix')
        load = h.nth(target, 'LOAD_FAST')
        unit = run('anchor_live_prefix', h.apply(h.pyc_bytes(prefix), h.patch(target, [(load.offset, h.OP['LOAD_FAST_BORROW'], None)])))
        assert next(o for o in unit['code_objects'] if o['qualified_name'] == 'prefix')['outcome'] == 'fallback', unit

        # Preserve every 3.14 locals-plus argument-kind bit while changing only
        # the serialized positional-only count. code.replace drops those bits.
        single = compile('from __future__ import annotations\ndef changed(value: int) -> str:\n return value\n',
                         'parameter.py', 'exec', dont_inherit=True)
        helper = h.find(single, '__annotate__')
        payload = h.pyc_bytes(single)
        assert payload.count(helper.co_code) == 1
        at = payload.index(helper.co_code)
        assert payload[at - 5] & 0x7f == ord('s')
        assert int.from_bytes(payload[at-21:at-17], 'little') == 1
        payload = payload[:at-21] + bytes(4) + payload[at-17:]
        kinds = b's' + (1).to_bytes(4, 'little') + b'\x22'
        assert payload.count(kinds) == 1
        payload = payload.replace(kinds, kinds[:-1] + b'\x26')
        unit = run('future_annotation_parameter_kind', payload)
        assert not unit['failed'], unit
        assert any(o['qualified_name'] == '__annotate__' and o['outcome'] == 'fallback' for o in unit['code_objects']), unit

    (a.work/'summary.json').write_text(json.dumps(rows, indent=2)+'\n')
    print(json.dumps(dict(cases=len(rows), structured=sum(r['structured'] for r in rows),
                          complete=sum(r['complete'] for r in rows))))


if __name__ == '__main__':
    main()

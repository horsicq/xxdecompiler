# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only ordinary 3.14 value proofs and one-fact refusals."""
import argparse, dis, json, struct, subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent))
import compare_code as oracle
import test_314_round2 as h
import damaged_pyc
import test_proof_gaps as bytecode

def header(payload, code, field, value):
    w = damaged_pyc.Walker(payload, '3.14'); w.walk(16)
    found = []
    for node in w.nodes:
        if node.type != ord('c'): continue
        raw = node.fields['code']
        if raw.payload and payload[slice(*raw.payload)] == code.co_code:
            found.append(dict(node.ints)[field])
    assert len(found) == 1, (field, found)
    data = bytearray(payload); struct.pack_into('<i', data, found[0], value)
    return bytes(data)

def interruptible_kind(payload, code):
    """Change the latch kind with its cache layout, keeping valid positions."""
    rows = bytecode.decode(code)
    latch = next(r for r in rows if r['name'] == 'JUMP_BACKWARD')
    latch['name'] = 'JUMP_BACKWARD_NO_INTERRUPT'
    raw = bytecode.assemble(rows)
    w = damaged_pyc.Walker(payload, '3.14'); w.walk(16)
    matches = [n for n in w.nodes if n.type == ord('c') and n.fields['code'].payload
        and payload[slice(*n.fields['code'].payload)] == code.co_code]
    assert len(matches) == 1
    replacements = []
    for field, value in [('code', raw), ('linetable', bytecode.no_lines(len(raw)))]:
        node = matches[0].fields[field]
        assert node.type == ord('s')
        replacements.append((node.start, node.end, bytes([ord('s') | (0x80 if node.flag else 0)])
            + struct.pack('<i', len(value)) + value))
    for first, last, value in sorted(replacements, reverse=True):
        payload = payload[:first] + value + payload[last:]
    return payload

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', required=True, type=Path)
    p.add_argument('--work', required=True, type=Path)
    p.add_argument('--baseline', action='store_true')
    p.add_argument('--refresh', action='store_true')
    a = p.parse_args(); a.work.mkdir(parents=True, exist_ok=True)
    root = Path(__file__).parent/'k60'; rows = []
    def run(name, payload, refused=None, positive=False):
        pyc, source = a.work/(name+'.pyc'), a.work/(name+'.py')
        pyc.write_bytes(payload)
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(source)], capture_output=True,
            timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        result = oracle.compare_paths(pyc, source, unit=unit)
        (a.work/(name+'.unit.json')).write_text(json.dumps(unit, indent=2)+'\n')
        (a.work/(name+'.compare.json')).write_text(json.dumps(result, indent=2)+'\n')
        if not a.baseline:
            assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
            assert unit['structured'] == sum(o['status'] == 'verified' for o in result['code_objects']), (name, unit, result)
            if positive: assert unit['complete'], (name, unit)
            if refused:
                target = next(o for o in unit['code_objects'] if o['qualified_name'] == refused)
                assert target['outcome'] != 'structured' and target['reason'], (name, unit)
        rows.append(dict(name=name, structured=unit['structured'], fallback=unit['fallback'], complete=unit['complete'],
            refused=refused, status=result['status'], verified=sum(o['status']=='verified' for o in result['code_objects'])))
        return source

    for path in sorted((root/'fixtures').glob('*.py')):
        c = compile(path.read_bytes(), path.name, 'exec', dont_inherit=True)
        source = run(path.stem, h.pyc_bytes(c), positive=True)
        if not a.baseline:
            expected = root/'expected'/path.name
            if a.refresh:
                expected.parent.mkdir(parents=True, exist_ok=True); expected.write_bytes(source.read_bytes())
            else: assert expected.read_bytes() == source.read_bytes(), path.name

    text = 'def f(prefix, a, b, c):\n return prefix, (a and b) or c\n'
    code = compile(text, 'counter.py', 'exec', dont_inherit=True); f = h.find(code, 'f')
    payload = h.pyc_bytes(code)
    copy = h.nth(f, 'COPY'); convert = h.nth(f, 'TO_BOOL'); first = h.nth(f, 'POP_JUMP_IF_FALSE')
    last = h.nth(f, 'POP_JUMP_IF_TRUE'); pop = h.nth(f, 'POP_TOP'); marker = h.nth(f, 'NOT_TAKEN')
    cases = [
        ('copy_depth', [(copy.offset, None, 2)]),
        ('copy_operand', [(copy.offset, h.OP['NOP'], 0)]),
        ('conversion', [(convert.offset, h.OP['NOP'], 0)]),
        ('conversion_operand', [(convert.offset, None, 1)]),
        ('marker', [(marker.offset, h.OP['NOP'], 0)]),
        ('marker_operand', [(marker.offset, None, 1)]),
        ('discard', [(pop.offset, h.OP['NOP'], 0)]),
        ('join_interior', [(last.offset, None, last.arg+1)]),
        ('discard_interior', [(first.offset, None, first.arg+1)]),
        ('checked_read', [(h.nth(f, 'LOAD_FAST').offset, h.OP['LOAD_FAST_CHECK'], None)]),
        ('borrowed_read', [(h.nth(f, 'LOAD_FAST').offset, h.OP['LOAD_FAST_BORROW'], None)]),
    ]
    for name, edits in cases:
        run(name, h.apply(payload, h.patch(f, edits)), refused='f')
    # Keep the enclosing body opaque so the pre-existing R5 unit-interface
    # defect cannot claim a malformed child's parent in this lane. R5 owns
    # that shared fix. The new child proof still has to refuse every bit.
    outer = compile('def outer(a,b,c):\n def f(prefix,a,b,c):\n  return prefix, (a and b) or c\n return (a and b) or c\n',
        'flags.py', 'exec', dont_inherit=True)
    inner = h.find(outer, 'outer.<locals>.f')
    for bit in (0x40, 0x2000000, 0x8000000, 16, 0x1000000):
        run('flags_%x'%bit, header(h.pyc_bytes(outer), inner, 'flags', inner.co_flags ^ bit), refused=inner.co_qualname)
    run('stack_size', header(payload, f, 'stacksize', f.co_stacksize+1), refused='f')
    # Each retained operand may have an effect; prefix values are never replayed.
    controls = [
        'def f(a,b,c):\n "documented"\n return (a and b) or c\n',
        'def f(*args, **kw):\n return (args and kw) or other()\n',
        'def outer():\n def f(a,b,c):\n  return (a and b) or c\n return f\n',
        'class C:\n def f(self,a,b,c):\n  return (a and b) or c\n',
        'def f(prefix,a,b,c):\n return prefix, (a and b) or (c or last())\n',
        'def f(prefix,a,b,c,d):\n return prefix, ((a and b) or c) and d\n',
        'from __future__ import annotations\ndef f(a,b,c):\n return (a and b) or c\n',
        'chosen = lambda a,b,c,obj: (obj.work(a) and b) or c\n',
    ]
    for i, text in enumerate(controls):
        run('control_%d'%i, h.pyc_bytes(compile(text, 'control.py', 'exec', dont_inherit=True)), positive=True)
    for name, text, target in [
        ('inline_plain_call', 'chosen = lambda a,b,c,obj: ((None or obj.work)(a) and b) or c\n', '<lambda>'),
        ('inline_class_plain_call', 'class Holder:\n chosen = lambda a,b,c,obj: ((None or obj.work)(a) and b) or c\n', 'Holder.<lambda>'),
    ]:
        run(name, h.pyc_bytes(compile(text, 'inline.py', 'exec', dont_inherit=True)), refused=target)
    for count in (32, 33):
        names = ['v%d'%i for i in range(count)]
        text = 'def f('+','.join(names+['last'])+'):\n return ('+' and '.join(names)+') or last\n'
        run('terms_%d'%count, h.pyc_bytes(compile(text, 'boundary.py', 'exec', dont_inherit=True)),
            positive=count == 32, refused='f' if count == 33 else None)
    for name, text, target in [
        ('protected', 'def f(a,b,c):\n try:\n  return (a and b) or c\n finally:\n  cleanup()\n', 'f'),
        ('generator', 'def f(a,b,c):\n yield (a and b) or c\n', 'f'),
        ('closure', 'def outer(a):\n def f(b,c):\n  return (a and b) or c\n return f\n', 'outer.<locals>.f'),
        ('removed_child_creation', 'def f(a,b,c):\n return (a and b) or c\n def spare():\n  return 7\n', 'f'),
    ]:
        run(name, h.pyc_bytes(compile(text, 'boundary.py', 'exec', dont_inherit=True)), refused=target)
    # The inverted spelling depends on the raw identity/member producer,
    # the true jump and its tracing marker, and the unchanged borrow flags.
    c = compile('def f(a,b):\n if not (a is b):\n  raise Error(a)\n return b\n',
        'identity.py', 'exec', dont_inherit=True); f = h.find(c, 'f')
    producer = h.nth(f, 'IS_OP'); marker = h.nth(f, 'NOT_TAKEN')
    load = h.nth(f, 'LOAD_FAST_BORROW_LOAD_FAST_BORROW')
    for name, edits in [
        ('identity_operand', [(producer.offset, None, 2)]),
        ('identity_marker', [(marker.offset, h.OP['NOP'], 0)]),
        ('identity_borrow', [(load.offset, h.OP['LOAD_FAST_LOAD_FAST'], None)]),
    ]:
        run(name, h.apply(h.pyc_bytes(c), h.patch(f, edits)), refused='f')
    # This is a different, valid compiler test handled by the established
    # None proof. It must keep strict credit, rather than count as a refusal.
    run('identity_none_control', h.apply(h.pyc_bytes(c), h.patch(f,
        [(h.nth(f, 'POP_JUMP_IF_TRUE').offset, h.OP['POP_JUMP_IF_NONE'], None)])), positive=True)
    c = compile('def f(a,b,c,guard):\n if guard:\n  consume()\n while a and (b or c):\n  a=step(a)\n return a\n',
        'loop_entry.py', 'exec', dont_inherit=True); f = h.find(c, 'f')
    jump = h.nth(f, 'POP_JUMP_IF_FALSE'); middle = h.nth(f, 'LOAD_FAST_BORROW', 2)
    run('loop_outside_entry', h.apply(h.pyc_bytes(c), h.patch(f,
        [(jump.offset, None, (middle.offset-jump.offset-4)//2)])), refused='f')
    # Near matches with an outside entry must not lend the new value proof
    # a prefix or a partial row. The original graph admission runs first.
    text = 'def f(prefix,a,b,c,guard):\n if guard:\n  consume()\n return prefix, (a and b) or c\n'
    c = compile(text, 'outside.py', 'exec', dont_inherit=True); f = h.find(c, 'f')
    jump = h.nth(f, 'POP_JUMP_IF_FALSE'); copy = h.nth(f, 'COPY')
    # A conditional has one cache word in 3.14, so its relative base is +4.
    arg = (copy.offset-jump.offset-4)//2
    run('outside_entry', h.apply(h.pyc_bytes(c), h.patch(f, [(jump.offset, None, arg)])), refused='f')
    c = compile('def f(a,b,c):\n while a and (b or c):\n  a=step(a)\n return a\n',
        'loop.py', 'exec', dont_inherit=True); f = h.find(c, 'f')
    latch = h.nth(f, 'JUMP_BACKWARD'); convert = h.nth(f, 'TO_BOOL')
    for name, edits in [
        ('loop_uninterruptible', [(latch.offset, h.OP['JUMP_BACKWARD_NO_INTERRUPT'], None)]),
        ('loop_header', [(latch.offset, None, latch.arg-1)]),
        ('loop_conversion_operand', [(convert.offset, None, 1)]),
        ('loop_marker', [(h.nth(f, 'NOT_TAKEN').offset, h.OP['NOP'], 0)]),
        ('loop_checked_read', [(h.nth(f, 'LOAD_FAST_BORROW').offset, h.OP['LOAD_FAST_CHECK'], None)]),
    ]:
        run(name, h.apply(h.pyc_bytes(c), h.patch(f, edits)), refused='f')
    run('loop_uninterruptible_valid_layout', interruptible_kind(h.pyc_bytes(c), f), refused='f')
    c = compile('def f(message):\n raise Failure("missing" if message is None else message)\n',
        'raise.py', 'exec', dont_inherit=True); f = h.find(c, 'f')
    raises = [o for o in dis.get_instructions(f) if o.opname == 'RAISE_VARARGS']
    assert len(raises) == 2
    call = h.nth(f, 'CALL', 1); load = h.nth(f, 'LOAD_FAST')
    for name, edits in [
        ('raise_arity', [(raises[-1].offset, None, 2)]),
        ('raise_copy_call', [(call.offset, None, call.arg+1)]),
        ('raise_copy_borrow', [(load.offset, h.OP['LOAD_FAST_BORROW'], None)]),
        ('raise_checked_read', [(load.offset, h.OP['LOAD_FAST_CHECK'], None)]),
        ('raise_marker', [(h.nth(f, 'NOT_TAKEN').offset, h.OP['NOP'], 0)]),
    ]:
        run(name, h.apply(h.pyc_bytes(c), h.patch(f, edits)), refused='f')
    (a.work/'summary.json').write_text(json.dumps(dict(cases=len(rows), rows=rows), indent=2)+'\n')
    print(json.dumps(dict(cases=len(rows), structured=sum(r['structured'] for r in rows), complete=sum(r['complete'] for r in rows))))

if __name__ == '__main__': main()

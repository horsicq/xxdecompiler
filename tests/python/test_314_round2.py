# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""CPython 3.14 round-2 gate: with via LOAD_SPECIAL, class __annotate__, all/any/tuple fast paths.

Fixtures under py314b/fixtures must recover completely and verify against the
compiler. Every new proof also gets hand-built bytecode counterexamples: a
compiled code object with one operand, opcode, flag or table entry changed.
Each must keep the changed code object a fallback; none may print source.
Inputs are compiled only, never executed."""
import argparse
import dis
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import warnings
sys.path.insert(0, str(Path(__file__).parent))
import compare_code as oracle

OP = dis.opmap


def pyc_bytes(code):
    return importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code)


def run_driver(driver, work, name, payload):
    pyc = work / (name + '.pyc')
    pyc.write_bytes(payload)
    proc = subprocess.run([str(driver.resolve()), str(pyc), str(work / (name + '.py'))], capture_output=True, timeout=60)
    assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
    return json.loads(proc.stdout)


def find(code, qualname):
    if code.co_qualname == qualname:
        return code
    for c in code.co_consts:
        if hasattr(c, 'co_code'):
            r = find(c, qualname)
            if r is not None:
                return r
    return None


def instructions(code):
    return [i for i in dis.get_instructions(code) if i.opname != 'CACHE']


def patch(code, edits):
    """edits on the target's wordcode: (offset, opcode or None, arg or None). The
    mutation is applied to the marshal bytes, because code.replace() drops the
    3.14 argument kind bits of the locals-plus table."""
    return ('code', code.co_code, edits)


def bytes_patch(old, new):
    return ('bytes', old, new)


def apply(data, mutation):
    kind, old, payload = mutation
    assert data.count(old) == 1, ('mutation anchor is not unique', old)
    at = data.index(old)
    if kind == 'bytes':
        assert len(payload) == len(old)
        return data[:at] + payload + data[at + len(old):]
    raw = bytearray(old)
    for offset, opcode, arg in payload:
        if opcode is not None:
            raw[offset] = opcode
        if arg is not None:
            raw[offset + 1] = arg
    return data[:at] + bytes(raw) + data[at + len(old):]


def nth(code, opname, index=0, arg=None):
    found = [i for i in instructions(code) if i.opname == opname and (arg is None or i.arg == arg)]
    return found[index]


# Each counterexample: (name, source, qualified name, mutation(code) -> code, expected reason prefix or None).
def with_swaps(c):
    s2, s3 = nth(c, 'SWAP', 0), nth(c, 'SWAP', 1)
    return patch(c, [(s2.offset, None, 3), (s3.offset, None, 2)])


def with_exit_call(c):
    call = [i for i in instructions(c) if i.opname == 'CALL' and i.arg == 3][0]
    return patch(c, [(call.offset, None, 2)])


def with_suppress_pop(c):
    pops = [i for i in instructions(c) if i.opname == 'POP_TOP']
    return patch(c, [(pops[-1].offset, OP['NOP'], 0)])


def with_enter_special(c):
    enter = nth(c, 'LOAD_SPECIAL', 1)
    return patch(c, [(enter.offset, None, 2)])


def with_lone_special(c):
    copy = nth(c, 'COPY', 0)
    return patch(c, [(copy.offset, OP['NOP'], 0)])


def async_borrow(c):
    load = nth(c, 'LOAD_FAST', 0)
    return patch(c, [(load.offset, OP['LOAD_FAST_BORROW'], None)])


def annotate_format(c):
    deref = nth(c, 'LOAD_DEREF', 0)
    load = nth(c, 'LOAD_FROM_DICT_OR_GLOBALS', 0)
    return patch(c, [(deref.offset, OP['LOAD_FAST_BORROW'], 0), (load.offset, OP['NOP'], 0)])


def annotate_compare(c):
    compare = nth(c, 'COMPARE_OP', 0)
    return patch(c, [(compare.offset, None, 4)])


def annotate_marker(c):
    marker = nth(c, 'NOT_TAKEN', 0)
    return patch(c, [(marker.offset, OP['NOP'], 0)])


def annotate_lookup(c):
    load = nth(c, 'LOAD_FROM_DICT_OR_GLOBALS', 0)
    return patch(c, [(load.offset, OP['LOAD_FROM_DICT_OR_DEREF'], 1)])


def annotate_key_order(c):
    # Keys loaded out of first-use order: the printed order cannot regenerate the table.
    first = [i for i in instructions(c) if i.opname == 'LOAD_CONST' and i.argval == 'first'][0]
    second = [i for i in instructions(c) if i.opname == 'LOAD_CONST' and i.argval == 'second'][0]
    return patch(c, [(first.offset, None, second.arg), (second.offset, None, first.arg)])


def fast_constant(c):
    common = nth(c, 'LOAD_COMMON_CONSTANT', 0)
    return patch(c, [(common.offset, None, 4)])


def fast_branch(c):
    branch = [i for i in instructions(c) if i.opname == 'POP_JUMP_IF_FALSE'][1]
    return patch(c, [(branch.offset, OP['POP_JUMP_IF_TRUE'], None)])


def fast_copy_flags(c):
    load = [i for i in instructions(c) if i.opname == 'LOAD_FAST_BORROW'][0]
    return patch(c, [(load.offset, OP['LOAD_FAST'], None)])


def no_fast_path(c):
    # The call compiled without a fast path, renamed to the builtin afterwards.
    return bytes_patch(b'alx', b'all')


WITH = "def f(a):\n    with a:\n        a.run()\n    return 1\n"
ASYNC = "async def f(a):\n    async with a as x:\n        await x.go()\n"
ANNOTATED = "class Box:\n    first: int\n    second: str = 'x'\n"
FAST = "def f(items):\n    return all(x for x in items)\n"
COUNTEREXAMPLES = [
    ('with_swaps', WITH, 'f', with_swaps, None),
    ('with_exit_call', WITH, 'f', with_exit_call, None),
    ('with_suppress_pop', WITH, 'f', with_suppress_pop, None),
    ('with_enter_special', WITH, 'f', with_enter_special, None),
    ('with_lone_special', WITH, 'f', with_lone_special, None),
    ('async_with_borrow', ASYNC, 'f', async_borrow, '3.14 borrowed-load flags'),
    ('annotate_reads_format', ANNOTATED, 'Box.__annotate__', annotate_format, None),
    ('annotate_guard_compare', ANNOTATED, 'Box.__annotate__', annotate_compare, None),
    ('annotate_guard_marker', ANNOTATED, 'Box.__annotate__', annotate_marker, None),
    ('annotate_lookup_kind', ANNOTATED, 'Box.__annotate__', annotate_lookup, None),
    ('annotate_key_order', ANNOTATED, 'Box.__annotate__', annotate_key_order, None),
    ('fast_wrong_builtin', FAST, 'f', fast_constant, '3.14 common constant'),
    ('fast_wrong_reduction', FAST, 'f', fast_branch, '3.14 common constant'),
    ('fast_copy_differs', FAST, 'f', fast_copy_flags, '3.14 common constant'),
    ('no_fast_path', FAST.replace('all(', 'alx('), 'f', no_fast_path, None),
]


def counterexamples(driver, work):
    for name, src, qual, mutate, reason in COUNTEREXAMPLES:
        module = compile(src, name + '.py', 'exec', dont_inherit=True, optimize=0)
        target = find(module, qual)
        assert target is not None, (name, qual)
        original = pyc_bytes(module)
        changed = apply(original, mutate(target))
        assert changed != original, name
        unit = run_driver(driver, work, name, changed)
        assert not unit['complete'], (name, 'mutated bytecode recovered completely')
        # The mutated object (or the class body that owns a class __annotate__) must not be structured.
        owner = qual[:-len('.__annotate__')] if qual.endswith('.__annotate__') else qual
        rows = [o for o in unit['code_objects'] if o['qualified_name'] in (qual, owner)]
        assert rows and all(o['outcome'] != 'structured' for o in rows), (name, rows)
        # Refused by the decompiler's proofs, not by bytecode validation.
        assert not any(o['reason'].startswith('validation') for o in rows), (name, rows)
        if reason:
            assert any(o['reason'].startswith(reason) for o in rows), (name, [o['reason'] for o in rows])
        # Unmutated input recovers: the refusal is caused by the mutation.
        clean = run_driver(driver, work, name + '_clean', original)
        assert all(o['outcome'] == 'structured' for o in clean['code_objects'] if o['qualified_name'] in (qual, owner)), (name, clean)
    return len(COUNTEREXAMPLES)


# Compiler output distinguishing "with" at a loop end from a trailing continue.
# K38 now proves the distinct suppression edges. Require strict verification
# of all three spellings; printing one spelling for both was a real mismatch.
LOOP_CONTROLS = {
    'while_with_end': "def f(a):\n    while True:\n        with a:\n            a.run()\n",
    'while_with_continue': "def f(a):\n    while True:\n        with a:\n            a.run()\n        continue\n",
    'for_with_continue': "def f(a, s):\n    for i in s:\n        with a:\n            a.run()\n        continue\n",
}


def loop_controls(driver, work):
    for name, src in LOOP_CONTROLS.items():
        code = compile(src, name + '.py', 'exec', dont_inherit=True, optimize=0)
        unit = run_driver(driver, work, name, pyc_bytes(code))
        rows = [o for o in unit['code_objects'] if o['qualified_name'] == 'f']
        result = oracle.compare_paths(work / (name + '.pyc'), work / (name + '.py'), unit=unit)
        assert rows and unit['complete'] and rows[0]['outcome'] == 'structured' and result['status'] == 'verified', (name, rows, result)
    return len(LOOP_CONTROLS)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    assert sys.implementation.name == 'cpython' and sys.version_info[:2] == (3, 14)
    a.work.mkdir(parents=True, exist_ok=True)
    root = Path(__file__).parent / 'py314b'
    expected = root / 'expected'
    expected.mkdir(exist_ok=True)
    rows = []
    for src in sorted((root / 'fixtures').glob('*.py')):
        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter('always')
            code = compile(src.read_bytes(), src.name, 'exec', dont_inherit=True, optimize=0)
        pyc = a.work / src.with_suffix('.pyc').name
        out = a.work / src.name
        pyc.write_bytes(pyc_bytes(code))
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(out)], capture_output=True, timeout=60)
        unit = json.loads(proc.stdout)
        result = oracle.compare_paths(pyc, out, unit=unit)
        row = dict(fixture=src.name, unit={k: unit[k] for k in ('complete', 'structured', 'fallback', 'failed')},
                   status=result['status'], reason=result.get('reason'), warnings=[str(w.message) for w in caught])
        snapshot = expected / src.name
        if a.update_snapshots:
            snapshot.write_bytes(out.read_bytes())
        row['snapshot'] = snapshot.exists() and snapshot.read_bytes() == out.read_bytes()
        rows.append(row)
        print(json.dumps(row), flush=True)
    checks = dict(counterexamples=counterexamples(a.driver, a.work), loop_controls=loop_controls(a.driver, a.work))
    print(json.dumps(checks), flush=True)
    (a.work / 'summary.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(), checks=checks, rows=rows), indent=2) + '\n')
    return int(any(r['status'] != 'verified' or not r['unit']['complete'] or not r['snapshot'] for r in rows))


if __name__ == '__main__':
    raise SystemExit(main())

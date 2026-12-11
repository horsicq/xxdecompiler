# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K59 compile-only source-allocation and loop-chain proofs. Never execute inputs."""
import argparse
import collections
import dis
import hashlib
import json
import opcode
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
from test_branches import write
from test_proof_gaps import decode, recode, rebuild
from test_k53 import swap_constants, swap_names

MINOR = sys.version_info[1]

def find(code, name):
    if code.co_name == name:
        return code
    for child in code.co_consts:
        if type(child) is types.CodeType:
            value = find(child, name)
            if value is not None:
                return value
    return None

def raw_change(code, name, change):
    raw = bytearray(code.co_code)
    matches = [i for i in dis.get_instructions(code) if i.opname == name]
    assert matches, (code.co_name, name)
    ins = matches[0]
    change(raw, ins)
    return code.replace(co_code=bytes(raw))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', type=Path, required=True)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--update-snapshots', action='store_true')
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=True)
    rows = []
    totals = collections.Counter()
    tag = 'py%d%d' % sys.version_info[:2]

    def check(name, code, target=None, snapshot=None):
        pyc = args.work/(name+'.pyc')
        output = args.work/(name+'.py')
        write(pyc, code)
        proc = subprocess.run([str(args.driver.resolve()), str(pyc), str(output)], capture_output=True,
                              timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        result = oracle.compare_paths(pyc, output, flags=code.co_flags & 0x1fe0000, unit=unit)
        assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
        assert unit['structured'] == sum(r['status']=='verified' for r in result['code_objects']), (name, unit, result)
        if target:
            objects = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == target]
            assert objects and all(o['outcome'] in ('fallback', 'failed') and o['reason'] for o in objects), (name, unit, result)
            totals['refusals'] += 1
        else:
            assert unit['complete'] and result['status']=='verified', (name, unit, result)
            totals['fixtures' if snapshot else 'controls'] += 1
        if snapshot:
            if args.update_snapshots:
                snapshot.parent.mkdir(parents=True, exist_ok=True)
                snapshot.write_bytes(output.read_bytes())
            assert snapshot.read_bytes() == output.read_bytes(), (name, 'snapshot differs')
        totals['verified_objects'] += unit['structured']
        record = dict(name=name, sha256=hashlib.sha256(pyc.read_bytes()).hexdigest(), unit=unit, comparison=result)
        rows.append(record)
        (args.work/(name+'.unit.json')).write_text(json.dumps(unit, indent=2)+'\n', encoding='utf-8')
        (args.work/(name+'.compare.json')).write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')

    fixture = 'terminal_tables' if MINOR == 14 else 'loop_chains'
    path = HERE/'k59/src'/(fixture+'.py')
    code = compile(path.read_bytes(), 'k59/'+path.name, 'exec', dont_inherit=True, optimize=0)
    check(fixture, code, snapshot=HERE/'k59/expected'/tag/path.name)
    if MINOR == 14:
        fold_path = HERE/'k59/src/folded_tables.py'
        fold_code = compile(fold_path.read_bytes(), 'k59/'+fold_path.name, 'exec', dont_inherit=True, optimize=0)
        check('folded_tables', fold_code, snapshot=HERE/'k59/expected'/tag/fold_path.name)
        check('fold_unused_constant', rebuild(fold_code, 'folded_limits', lambda c: c.replace(co_consts=c.co_consts+('trailer',))), 'folded_limits')
        def duplicate(c):
            v = next(v for v in c.co_consts if type(v) is int and v > 255)
            return c.replace(co_consts=c.co_consts+(v,))
        check('fold_duplicate_constant', rebuild(fold_code, 'folded_limits', duplicate), 'folded_limits')
        # K91's late fold respelling spells 4294967295 as '4294967294 + 1' (verified);
        # its operands stop at 32 bits, so the first refused bound is now 2**33 - 1.
        for value in (4294967294, 4294967295, 8589934591):
            shift = 32 if value < 4294967296 else 33
            boundary = compile('def bound(obj):\n    "Integer bound."\n    obj.value = (1 << %d) - %d\n' % (shift, (1 << shift)-value), 'k59/integer-bound', 'exec', dont_inherit=True, optimize=0)
            check('integer_%d'%value, boundary, 'bound' if value == 8589934591 else None)
        for count in (32, 33):
            source = 'def fold_attempts(obj):\n    "Bounded integer allocations."\n'
            for i in range(count):
                source += '    obj.x%d = (1 << 18) + %d\n' % (i, i*2)
            boundary = compile(source, 'k59/fold-attempts', 'exec', dont_inherit=True, optimize=0)
            check('fold_attempts_%d'%count, boundary, 'fold_attempts' if count == 33 else None)
        for count in (64, 65):
            source = 'def fold_nodes(obj):\n    "Bounded changed expressions."\n'
            for i in range(count):
                source += '    obj.x%d = 1024 * 256\n' % i
            boundary = compile(source, 'k59/fold-nodes', 'exec', dont_inherit=True, optimize=0)
            check('fold_nodes_%d'%count, boundary, 'fold_nodes' if count == 65 else None)
        name = 'terminal_else'
        changed = rebuild(code, name, lambda c: c.replace(co_consts=c.co_consts+('unused trailer',)))
        check('unused_constant', changed, name)
        changed = rebuild(code, name, lambda c: c.replace(co_flags=c.co_flags & ~2))
        check('missing_newlocals', changed, name)
        changed = rebuild(code, name, lambda c: c.replace(co_consts=tuple(17 if v is None else v for v in c.co_consts)))
        check('different_return_value', changed, name)
        changed = rebuild(code, name, lambda c: raw_change(c, 'RETURN_VALUE', lambda raw, i: raw.__setitem__(i.offset+1, 1)))
        check('return_operand', changed, name)
        changed = rebuild(code, name, lambda c: swap_names(c, 'wake', 'ValueError'))
        check('name_order', changed, name)
        c = find(code, name)
        first = next(i for i,v in enumerate(c.co_consts) if v is False)
        second = next(i for i,v in enumerate(c.co_consts) if v == 'not ready')
        check('constant_order', rebuild(code, name, lambda c: swap_constants(c, first, second)), name)
        # K91's tail merge (K91_DEPTH 48) recovers chains past the K59 bound of 32.
        for count in (32, 33, 48, 49):
            source = 'def boundary(obj):\n    "Bounded terminal alternatives."\n'
            for i in range(count):
                source += '    %s obj.p%d:\n        obj.f%d()\n' % ('if' if not i else 'elif', i, i)
            source += "    else:\n        raise ValueError('end')\n"
            boundary = compile(source, 'k59/boundary', 'exec', dont_inherit=True, optimize=0)
            check('boundary_%d'%count, boundary, 'boundary' if count == 49 else None)
    else:
        entry_source = ('def incoming(enabled, value, rows):\n'
                        '    for i in range(len(rows)):\n'
                        '        if enabled:\n'
                        '            tick()\n'
                        "        if value == rows[i] != ':':\n"
                        '            consume(rows[i])\n'
                        '    return False\n')
        entry_code = compile(entry_source, 'k59/incoming', 'exec', dont_inherit=True, optimize=0)
        check('incoming_control', entry_code)
        def outside_entry(c):
            r = decode(c)
            edge = next(x for x in r if x['name']=='POP_JUMP_IF_FALSE')
            body = next(x['target'] for x in r if x['name']=='JUMP_FORWARD')
            edge['target'] = body
            return recode(c, r)
        check('outside_entry_into_true_suite', rebuild(entry_code, 'incoming', outside_entry), 'incoming')
        for count in (63, 64, 65):
            names = ['rows'] + ['p%d'%i for i in range(1, count)]
            source = ('def local_boundary('+', '.join(names)+'):\n'
                      '    for value in rows:\n'
                      '        if %s == value != ":":\n'
                      '            consume(value)\n'
                      '    return False\n') % names[-1]
            boundary = compile(source, 'k59/local-boundary', 'exec', dont_inherit=True, optimize=0)
            check('local_slot_%d_original'%count, boundary, 'local_boundary' if count>=64 else None)
            if count>=64:
                def erase_checks(c):
                    raw = bytearray(c.co_code)
                    for ins in dis.get_instructions(c):
                        if ins.opname=='LOAD_FAST_CHECK': raw[ins.offset] = opcode.opmap['LOAD_FAST']
                    return c.replace(co_code=bytes(raw))
                check('local_slot_%d_erased_check'%count, rebuild(boundary, 'local_boundary', erase_checks), 'local_boundary')
        name = 'loop_chain'
        check('stacksize_metadata', rebuild(code, name, lambda c: c.replace(co_stacksize=c.co_stacksize+1)), name)
        changed = rebuild(code, name, lambda c: raw_change(c, 'LOAD_FAST', lambda raw,i: raw.__setitem__(i.offset, opcode.opmap['LOAD_FAST_CHECK'])))
        check('checked_parameter_load', changed, name)
        changed = rebuild(code, name, lambda c: c.replace(co_flags=c.co_flags & ~2))
        check('missing_newlocals', changed, name)
        def uninterruptible(c):
            r = decode(c)
            next(x for x in r if x['name']=='JUMP_BACKWARD')['name'] = 'JUMP_BACKWARD_NO_INTERRUPT'
            return recode(c, r)
        changed = rebuild(code, name, uninterruptible)
        check('uninterruptible_false_edge', changed, name)
        def polarity(c):
            return raw_change(c, 'POP_JUMP_IF_TRUE', lambda raw,i: raw.__setitem__(i.offset, opcode.opmap['POP_JUMP_IF_FALSE']))
        check('last_test_polarity', rebuild(code, name, polarity), name)
        def forward_target(c):
            r = decode(c)
            edge = next(x for x in r if x['name']=='JUMP_FORWARD')
            edge['target'] += 1
            return recode(c, r)
        check('true_edge_skips_first_load', rebuild(code, name, forward_target), name)
        def latch_target(c):
            r = decode(c)
            edge = next(x for x in r if x['name']=='JUMP_BACKWARD')
            edge['target'] += 1
            return recode(c, r)
        check('false_edge_enters_loop_body', rebuild(code, name, latch_target), name)
        if MINOR == 13:
            changed = rebuild(code, name, lambda c: raw_change(c, 'COMPARE_OP', lambda raw,i: raw.__setitem__(i.offset+1, i.arg ^ 16)))
            check('comparison_boolean_flag', changed, name)
    (args.work/'report.json').write_text(json.dumps(dict(release=tag, totals=totals, cases=rows), indent=2)+'\n', encoding='utf-8')
    print(tag, dict(totals))

if __name__ == '__main__':
    main()

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K71 compiler controls and single-fact refusals. Inputs are never executed."""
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
from test_proof_gaps import decode, assemble, table_parse, table_build
from test_release_guards import replace as code_replace, rebuild

MINOR = sys.version_info[1]


def find(code, name):
    if code.co_name == name:
        return code
    for child in code.co_consts:
        if type(child) is types.CodeType:
            answer = find(child, name)
            if answer is not None:
                return answer


def raw_edit(code, select, change):
    raw = bytearray(code.co_code)
    ins = next(i for i in dis.get_instructions(code) if select(i))
    change(raw, ins)
    return code_replace(code, co_code=bytes(raw))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    totals, rows = collections.Counter(), []

    def check(name, code, target=None, complete=False, snapshot=None):
        pyc, source = a.work/(name+'.pyc'), a.work/(name+'.py')
        write(pyc, code)
        run = subprocess.run([str(a.driver.resolve()), str(pyc), str(source)], capture_output=True,
            timeout=120, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        # A native input refusal earns no structured credit. Recovery refusals
        # below must identify the target, preserving verified parents/siblings.
        if run.returncode == 1:
            assert target and run.stderr and not run.stdout, (name, run.returncode, run.stderr)
            row = dict(name=name, target=target, native_refusal=run.stderr.decode(errors='replace'))
            totals['native_refusals'] += 1
        else:
            assert run.returncode in (0, 2), (name, run.returncode, run.stderr)
            unit = json.loads(run.stdout)
            unit_path = a.work/(name+'.unit.json')
            unit_path.write_text(json.dumps(unit, indent=2)+'\n')
            compare = subprocess.run([sys.executable, '-I', '-B', str(HERE/'compare_code.py'),
                '--original', str(pyc), '--source', str(source), '--unit-report', str(unit_path),
                '--flags', str(code.co_flags & 0x1fe0000), '--json'], capture_output=True, timeout=120,
                creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            assert compare.returncode == 0, (name, compare.stdout, compare.stderr)
            result = json.loads(compare.stdout)
            assert result['status'] in ('verified', 'incomplete'), (name, unit, result)
            assert unit['structured'] == sum(o['status']=='verified' for o in result['code_objects']), (name, unit, result)
            if target:
                selected = [o for o in unit['code_objects'] if o['qualified_name'].split('.')[-1] == target]
                assert selected and all(o['outcome'] in ('fallback', 'failed') and o['reason'] for o in selected), (name, 'must refuse', unit, result)
                totals['refusals'] += 1
                totals['validation_refusals'] += any(o['outcome']=='failed' for o in selected)
            elif complete:
                assert unit['complete'] and result['status']=='verified', (name, unit, result)
                totals['controls'] += 1
            else:
                totals['explorations'] += 1
            if snapshot:
                if a.update_snapshots:
                    snapshot.parent.mkdir(parents=True, exist_ok=True)
                    snapshot.write_bytes(source.read_bytes())
                assert snapshot.read_bytes() == source.read_bytes(), (name, 'snapshot')
                totals['snapshots'] += 1
            totals['verified_objects'] += unit['structured']
            row = dict(name=name, target=target, unit=unit, comparison=result)
            (a.work/(name+'.compare.json')).write_text(json.dumps(result, indent=2)+'\n')
        row['input_sha256'] = hashlib.sha256(pyc.read_bytes()).hexdigest()
        rows.append(row)
        (a.work/'summary.json').write_text(json.dumps(dict(release=tag, totals=totals, cases=rows), indent=2)+'\n')

    fixtures = {}
    for label, target in [('handler_tail', 'choose_route'), ('for_return', 'first_ready'),
                          ('for_terminal', 'first_result'), ('handler_latch', 'first_success'),
                          ('terminal_marker', 'marked_result'), ('for_else_return', 'converted_result'),
                          ('branching_tail', 'choose_branch')]:
        data = (HERE/'k71/src'/(label+'.py')).read_bytes()
        code = compile(data, 'k71/'+label+'.py', 'exec', dont_inherit=True, optimize=0)
        fixtures[label] = code
        full = (11 <= MINOR <= 13 if label in ('handler_tail', 'for_else_return', 'branching_tail') else
                12 <= MINOR <= 13 if label in ('for_terminal', 'handler_latch') else MINOR <= 13)
        check(label, code, complete=full, snapshot=HERE/'k71/expected'/tag/(label+'.py'))
        for opt in (1, 2):
            check(label+'-opt%d'%opt, compile(data, 'k71/'+label+'.py', 'exec', dont_inherit=True, optimize=opt), complete=full)
        nested = 'def enclosing():\n'+''.join('    '+line+'\n' for line in data.decode().splitlines())+'    return None\n'
        check(label+'-nested', compile(nested, 'k71/nested', 'exec', dont_inherit=True, optimize=0), complete=full)
        # Attribution against the frozen I9 driver retains existing controls.
        # The strict one-fact bank targets paths newly admitted on 3.12/3.13.
        if not full or (MINOR < 12 and label != 'for_else_return') or label == 'handler_latch':
            continue
        fn = find(code, target)
        changes = [
            ('stack-size', lambda x:code_replace(x, co_stacksize=x.co_stacksize+1)),
            ('newlocals', lambda x:code_replace(x, co_flags=x.co_flags & ~2)),
            ('optimized', lambda x:code_replace(x, co_flags=x.co_flags & ~1)),
            ('unused-constant', lambda x:code_replace(x, co_consts=x.co_consts+('unvisited trailer',))),
            ('unused-name', lambda x:code_replace(x, co_names=x.co_names+('unvisited_name',))),
            ('restore-operand', lambda x:raw_edit(x, lambda i:i.opname=='POP_EXCEPT', lambda raw,i:raw.__setitem__(i.offset+1, 1))),
            ('unwind-copy', lambda x:raw_edit(x, lambda i:i.opname=='COPY', lambda raw,i:raw.__setitem__(i.offset+1, 2))),
            ('unwind-reraise', lambda x:raw_edit(x, lambda i:i.opname=='RERAISE' and i.arg==1, lambda raw,i:raw.__setitem__(i.offset+1, 2))),
            ('return-operand', lambda x:raw_edit(x, lambda i:i.opname=='RETURN_VALUE', lambda raw,i:raw.__setitem__(i.offset+1, 1))),
        ]
        if MINOR >= 12:
            changes.append(('checked-parameter', lambda x:raw_edit(x, lambda i:i.opname=='LOAD_FAST' and i.arg==0,
                lambda raw,i:raw.__setitem__(i.offset, opcode.opmap['LOAD_FAST_CHECK']))))
        if label in ('for_return', 'for_terminal', 'terminal_marker', 'for_else_return'):
            changes += [
                ('pop-operand', lambda x:raw_edit(x, lambda i:i.opname=='POP_TOP', lambda raw,i:raw.__setitem__(i.offset+1, 1))),
                ('swap-operand', lambda x:raw_edit(x, lambda i:i.opname=='SWAP', lambda raw,i:raw.__setitem__(i.offset+1, 3))),
                ('uninterruptible-latch', lambda x:raw_edit(x, lambda i:i.opname=='JUMP_BACKWARD',
                    lambda raw,i:raw.__setitem__(i.offset, opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT']))),
            ]
        if label == 'handler_latch':
            changes.append(('uninterruptible-latch', lambda x:raw_edit(x, lambda i:i.opname=='JUMP_BACKWARD',
                lambda raw,i:raw.__setitem__(i.offset, opcode.opmap['JUMP_BACKWARD_NO_INTERRUPT']))))
        for label2, change in changes:
            check(label+'-'+label2, rebuild(code, target, change), target=target)
        if MINOR >= 11:
            entries = table_parse(fn.co_exceptiontable)
            for idx, entry in enumerate(entries):
                for field in (0, 1, 2, 3, 4):
                    edited = [list(v) for v in entries]
                    edited[idx][field] = (entry[field]+(4 if field == 1 else 2) if field < 3 else
                                          entry[field]+1 if field == 3 else entry[field]^1)
                    check(label+'-table-%d-%d'%(idx,field), rebuild(code, target,
                        lambda x,t=edited:code_replace(x, co_exceptiontable=table_build(t))), target=target)
            def interior_entry(x):
                rs = decode(x)
                edge = next(r for r in rs if 'POP_JUMP' in r['name'] and r['target'] is not None)
                edge['target'] += 1
                return code_replace(x, co_code=assemble(rs))
            check(label+'-interior-entry', rebuild(code, target, interior_entry), target=target)
    if MINOR in (12, 13):
        # Exactly 511, 512 and 513 normalized instructions in the normal
        # else span, including the expanded fast-slot pairs on 3.13.
        for size, extra in [(511, '        del discard\n'), (512, '        discard = discard\n'),
                            (513, '        discard = discard\n        del discard\n')]:
            text = ('def wide_return(parcel, discard):\n    try:\n        action = parcel.action\n'
                    '    except AttributeError:\n        pass\n    else:\n        value = action()\n'
                    + '        value = value + 1\n'*126 + extra + '        return value\n    return parcel.default\n')
            code = compile(text, 'k71/boundary', 'exec', dont_inherit=True, optimize=0)
            fn = find(code, 'wide_return')
            e = list(dis.Bytecode(fn).exception_entries)[0]
            span = sum(2 if i.opname in ('LOAD_FAST_LOAD_FAST','STORE_FAST_LOAD_FAST','STORE_FAST_STORE_FAST','RETURN_CONST')
                       else 1 for i in dis.get_instructions(fn) if e.end <= i.offset < e.target and i.opname!='EXTENDED_ARG')
            assert span == size, (size, span)
            check('tail-limit-%d'%size, code, target='wide_return' if size > 512 else None, complete=size <= 512)
    print(json.dumps(dict(release=tag, totals=totals), sort_keys=True))


if __name__ == '__main__':
    main()

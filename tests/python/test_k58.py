# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only handler spans and one-fact bytecode refusal cases."""
import argparse
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import types

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle
import test_proof_gaps as bytecode

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--driver', type=Path, required=True)
    p.add_argument('--work', type=Path, required=True)
    p.add_argument('--update-snapshots', action='store_true')
    p.add_argument('--observe', action='store_true')
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    tag = 'py%d%d' % sys.version_info[:2]
    records = []

    def run(name, code, optimize=0, refused=None):
        pyc = a.work/(name+'.pyc'); output = a.work/(name+'.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
        proc = subprocess.run([str(a.driver.resolve()), str(pyc), str(output)], capture_output=True,
                              timeout=60, creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        if refused == '<module>' and proc.returncode == 1 and not proc.stdout:
            assert b'SOURCE requires a module root' in proc.stderr, (name, proc.stderr)
            records.append(dict(name=name, outcome='refused', structured=0, diagnostic=proc.stderr.decode('utf-8','replace')))
            return output, dict(structured=0, code_objects=[])
        assert proc.returncode in (0, 2), (name, proc.returncode, proc.stderr)
        unit = json.loads(proc.stdout)
        (a.work/(name+'.unit.json')).write_text(json.dumps(unit, indent=2)+'\n')
        if unit['structured']:
            result = oracle.compare_paths(pyc, output, flags=code.co_flags & 0x1fe0000, unit=unit, optimize=optimize)
        else:
            compile(output.read_bytes(), name, 'exec', dont_inherit=True, optimize=optimize)
            result = dict(status='incomplete', reason='all code objects refused')
        assert result['status'] in ('verified', 'incomplete'), (name, result)
        (a.work/(name+'.compare.json')).write_text(json.dumps(result, indent=2)+'\n')
        if refused:
            hits = [o for o in unit['code_objects'] if o['qualified_name'] == refused
                    or o['qualified_name'] == refused.rsplit('.', 1)[-1]]
            assert len(hits) == 1, (name, refused, hits)
            hit = hits[0]
            assert hit['outcome'] != 'structured' and hit['reason'], (name, hit)
        records.append(dict(name=name, outcome=result['status'], structured=unit['structured'],
                            objects=unit['code_objects']))
        return output, unit

    for family in ('handlers', 'protected_else'):
        source = (HERE/'k58/src'/(family+'.py')).read_bytes()
        for opt in range(3):
            code = compile(source, family+'.py', 'exec', dont_inherit=True, optimize=opt)
            output, unit = run(family+'-opt%d' % opt, code, opt)
            if family == 'protected_else' and sys.version_info[1] == 12:
                hit = next(o for o in unit['code_objects'] if o['qualified_name'] == 'cloned_else_tail')
                assert hit['outcome'] != 'structured' and hit['reason'], hit
            if not a.observe:
                required = {'classify_handler','compound_handler','handler_for','handler_named','handler_continue','handler_two'}
                if family == 'protected_else':
                    required = {'try_branch','with_branch','explicit_none','nested_branch'}
                elif sys.version_info[1] >= 11:
                    required.update(('compound_handler', 'compound_named'))
                for name in required:
                    hit = next(o for o in unit['code_objects'] if o['qualified_name'] == name)
                    assert hit['outcome'] == 'structured', (tag, name, hit)
            if opt == 0:
                snapshot = HERE/'k58/expected'/tag/(family+'.py')
                if a.update_snapshots:
                    snapshot.parent.mkdir(parents=True, exist_ok=True)
                    snapshot.write_bytes(output.read_bytes())
                elif not a.observe:
                    assert snapshot.read_bytes() == output.read_bytes(), (tag, family, 'snapshot')

    if sys.version_info[1] >= 11:
        source = (HERE/'k58/src/handlers.py').read_bytes()
        code = compile(source, 'handlers.py', 'exec', dont_inherit=True, optimize=0)
        body = next(k for k in code.co_consts if type(k) is types.CodeType and k.co_name == 'compound_handler')
        table = bytecode.table_parse(body.co_exceptiontable)
        # The handler body belongs to a lasti cleanup entry, after its dispatch.
        own = next(i for i, e in enumerate(table) if e[4] and e[0] <= table[0][2] < e[1])
        for field, value, label in ((3, table[own][3]+1, 'handler-depth'),
                                    (4, 0, 'handler-lasti')):
            changed = [list(e) for e in table]
            changed[own][field] = value
            altered = body.replace(co_exceptiontable=bytecode.table_build(changed))
            mutant = bytecode.rebuild(code, body.co_name, lambda unused: altered)
            run(label, mutant, refused=body.co_name)

        if 'LOAD_FAST_CHECK' in bytecode.opcode.opmap:
            ops = bytecode.decode(body)
            load = next(r for r in ops if r['name'] == 'LOAD_FAST' and r['offset'] > table[0][2])
            raw = bytearray(body.co_code)
            raw[load['offset']] = bytecode.opcode.opmap['LOAD_FAST_CHECK']
            altered = body.replace(co_code=bytes(raw))
            run('handler-checked-parameter', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)

        # A dispatch edge cannot enter the statement run after the match.
        ops = bytecode.decode(body)
        dispatch = next(r for r in ops if r['name'] == 'CHECK_EXC_MATCH')
        test = next(r for r in ops if r['offset'] == dispatch['end'])
        destination = next(r for r in ops if r['offset'] > test['end'] and r['name'] == 'LOAD_FAST')
        raw = bytearray(body.co_code)
        raw[test['offset']+1] = (destination['offset']-test['end'])//2
        altered = body.replace(co_code=bytes(raw))
        run('handler-dispatch-interior', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)

        changed = [list(e) for e in table]
        pop = next(r for r in ops if r['name'] == 'POP_EXCEPT')
        body_entry = next(i for i, e in enumerate(changed) if e[0] < pop['offset'] and e[1] == pop['offset'])
        changed[body_entry][1] = pop['end']
        altered = body.replace(co_exceptiontable=bytecode.table_build(changed))
        run('handler-covered-pop-except', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)

        if 'LOAD_FAST_CHECK' in bytecode.opcode.opmap:
            load = next(r for r in ops if r['name'] == 'LOAD_FAST')
            raw = bytearray(body.co_code); raw[load['offset']] = bytecode.opcode.opmap['LOAD_FAST_CHECK']
            altered = body.replace(co_code=bytes(raw))
            run('try-checked-parameter', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)

    code = compile((HERE/'k58/src/handlers.py').read_bytes(), 'handlers.py', 'exec', dont_inherit=True)
    body = next(k for k in code.co_consts if type(k) is types.CodeType and k.co_name == 'compound_handler')
    altered = body.replace(co_flags=body.co_flags ^ 16)
    run('handler-nested-flag', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)
    altered = body.replace(co_flags=body.co_flags & ~3)
    run('handler-missing-function-flags', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)
    altered = body.replace(co_flags=body.co_flags ^ 0x1000000)
    run('handler-future-flags', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)
    altered = body.replace(co_flags=body.co_flags | 0x100)
    run('handler-iterable-coroutine-flag', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)
    run('module-function-flags', code.replace(co_flags=code.co_flags | 3), refused='<module>')
    ops = bytecode.decode(body)
    # A conditional entry into an arm's join has different marker ownership.
    join = next(i for i, r in enumerate(ops) if r['name'] == 'JUMP_FORWARD' and i > next(i for i,r in enumerate(ops) if r['name'] in ('CHECK_EXC_MATCH','JUMP_IF_NOT_EXC_MATCH')))
    test = next(i for i,r in enumerate(ops) if i < join and r['name'].startswith('POP_JUMP')
                and i > next(i for i,r in enumerate(ops) if r['name'] in ('CHECK_EXC_MATCH','JUMP_IF_NOT_EXC_MATCH')))
    changed = [dict(r) for r in ops]; changed[test]['target'] = join
    raw = bytecode.assemble(changed); assert len(raw) == len(body.co_code)
    altered = body.replace(co_code=raw)
    run('handler-test-enters-join', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)
    changed = [dict(r) for r in ops]
    changed[test]['target'] = next(i for i,r in enumerate(ops) if r['name'] == 'POP_EXCEPT')
    raw = bytecode.assemble(changed); assert len(raw) == len(body.co_code)
    altered = body.replace(co_code=raw)
    run('handler-test-enters-restoration', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)

    # Original admission must cover children and class creation sites too.
    import textwrap
    original = (HERE/'k58/src/handlers.py').read_text()
    for kind, prefix in (('nested', 'def outer():\n'), ('class', 'class Holder:\n')):
        wrapped = compile(prefix+textwrap.indent(original,'    '), kind+'.py', 'exec', dont_inherit=True)
        run(kind+'-control', wrapped)
        mutated = bytecode.rebuild(wrapped, 'compound_handler', lambda child: child.replace(co_flags=child.co_flags ^ 16))
        target = ('outer.<locals>.' if kind=='nested' else 'Holder.')+'compound_handler'
        run(kind+'-flags', mutated, refused=target)
    if sys.version_info[1] >= 12:
        wrapped = compile('items = [lambda: value for value in source]\n', 'implicit-scope.py', 'exec', dont_inherit=True)
        unused, unit = run('implicit-scope-control', wrapped)
        assert not any('inconsistent function or nested code flags' in o['reason'] for o in unit['code_objects'])

    if sys.version_info[1] == 10:
        code = compile((HERE/'k58/src/handlers.py').read_bytes(), 'handlers.py', 'exec', dont_inherit=True)
        body = next(k for k in code.co_consts if type(k) is types.CodeType and k.co_name == 'compound_handler')
        ops = bytecode.decode(body)
        jump = next(r for r in ops if r['name'] == 'JUMP_FORWARD' and r['offset'] > next(x['offset'] for x in ops if x['name'] == 'JUMP_IF_NOT_EXC_MATCH'))
        raw = bytearray(body.co_code)
        raw[jump['offset']] = bytecode.opcode.opmap['JUMP_ABSOLUTE']
        raw[jump['offset']+1] = ops[jump['target']]['offset']//2
        altered = body.replace(co_code=bytes(raw))
        run('handler-jump-kind', bytecode.rebuild(code, body.co_name, lambda unused: altered), refused=body.co_name)

    code = compile((HERE/'k58/src/protected_else.py').read_bytes(), 'protected_else.py', 'exec', dont_inherit=True)
    body = next(k for k in code.co_consts if type(k) is types.CodeType and k.co_name == 'with_branch')
    ops = bytecode.decode(body)
    at = next(i for i, row in enumerate(ops) if row['name'] in ('RETURN_CONST','RETURN_VALUE'))
    load = ops[at] if ops[at]['name'] == 'RETURN_CONST' else ops[at-1]
    assert load['name'] in ('LOAD_CONST','RETURN_CONST') and body.co_consts[load['arg']] is None
    raw = bytearray(body.co_code)
    raw[load['offset']+1] = next(i for i, value in enumerate(body.co_consts) if isinstance(value, str))
    modified = body.replace(co_code=bytes(raw))
    run('none-non-none-exit', bytecode.rebuild(code, body.co_name, lambda unused: modified), refused=body.co_name)

    if sys.version_info[1] >= 11:
        table = bytecode.table_parse(body.co_exceptiontable)
        index = next(i for i, e in enumerate(table) if any(r['name'] == 'POP_EXCEPT' and r['offset'] == e[1] for r in ops))
        pop = next(r for r in ops if r['offset'] == table[index][1])
        changed = [list(e) for e in table]; changed[index][1] = pop['end']
        modified = body.replace(co_exceptiontable=bytecode.table_build(changed))
        run('none-with-covered-restoration', bytecode.rebuild(code, body.co_name, lambda unused: modified), refused=body.co_name)
    if sys.version_info[1] >= 12:
        code = compile((HERE/'k58/src/protected_else.py').read_bytes(), 'protected_else.py', 'exec', dont_inherit=True)
        body = next(k for k in code.co_consts if type(k) is types.CodeType and k.co_name == 'with_branch')
        rows = bytecode.decode(body)
        at = next(i for i, row in enumerate(rows) if row['name'] == 'RETURN_CONST')
        # Expand just the raw return spelling. Canonical instructions and
        # every existing jump/table endpoint retain their original identities.
        changed = [dict(row) for row in rows]
        changed[at] = bytecode.ins('LOAD_CONST', rows[at]['arg'])
        changed.insert(at+1, bytecode.ins('RETURN_VALUE'))
        for row in changed:
            if row['target'] is not None and row['target'] > at:
                row['target'] += 1
        raw = bytecode.assemble(changed)
        modified = body.replace(co_code=raw)
        new_rows = bytecode.decode(modified)
        offsets = {row['offset']: new_rows[i+(i>at)]['offset'] for i, row in enumerate(rows)}
        offsets[len(body.co_code)] = len(raw)
        table = [[offsets[e[0]], offsets[e[1]], offsets[e[2]], e[3], e[4]]
                 for e in bytecode.table_parse(body.co_exceptiontable)]
        modified = modified.replace(co_exceptiontable=bytecode.table_build(table), co_linetable=bytecode.no_lines(len(raw)))
        mutant = bytecode.rebuild(code, body.co_name, lambda unused: modified)
        run('none-raw-return', mutant, refused=body.co_name)

    (a.work/'summary.json').write_text(json.dumps(records, indent=2)+'\n')
    print(tag, len(records), 'compile-only cases passed')

if __name__ == '__main__':
    main()

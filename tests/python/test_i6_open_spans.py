# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K47/K48 composition: original controls and hostile span admission, compile only."""
import argparse,json,sys,sysconfig
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import test_release_guards as support
import test_i4fix_review as runner
import test_proof_gaps as bytecode

def controls():
    guard=' if not a and b:\n  note(a)\n'
    assertion=' assert a and b\n'
    protected=' try:\n  note(b)\n except ValueError:\n  note(a)\n'
    for label,statement in [('negated',guard),('assertion',assertion),('value',' value=(a and b and c) or d\n')]:
        prefix='def f(a,b,c,d,note):\n'
        yield label+'_before',support.module(prefix+statement+protected+' return d\n')
        suite=' try:\n'+''.join(' '+l+'\n' for l in statement.rstrip().splitlines())+'  note(d)\n except ValueError:\n  note(c)\n'
        yield label+'_suite',support.module(prefix+suite+' return d\n')
    yield 'shared_tail',support.module(
        'def f(a,b,c,d,note):\n'
        ' if a:\n'
        '  try:\n   note(b)\n  except ValueError:\n   return\n'
        ' elif b and c:\n  note(d)\n'
        ' elif d is not None:\n'
        '  if a:\n   note(b)\n  elif c:\n   note(d)\n'
        '  d.value=None\n')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--driver',type=Path,required=True)
    p.add_argument('--work',type=Path,required=True);p.add_argument('--observe',action='store_true');a=p.parse_args()
    a.work.mkdir(parents=True,exist_ok=True);rows=[];failures=[]
    def run(name,code,expect):
        row=runner.run_case(str(a.driver.resolve()),str(a.work),name,code);errors=runner.problems(row,expect)
        body=next((o for o in row.get('unit',{}).get('code_objects',[]) if o['qualified_name']=='f'),None)
        if expect=='refused' and body and (body['outcome']=='structured' or not body['reason']):errors.append('mutated body accepted')
        row.update(expect=expect,errors=errors);rows.append(row)
        if errors:failures.append(name)
        print(name,row['status'],body['outcome'] if body else 'rejected',errors or 'PASS',flush=True)
        return row
    for name,code in controls():
        run(name,code,'safe' if name=='shared_tail' else 'verified')
        run(name+'_stack_floor',support.rebuild(code,'f',lambda c:c.replace(co_stacksize=0)),'refused')
    if sys.version_info[:2]>=(3,11):
        code=next(controls())[1]
        run('no_exception_ownership',support.rebuild(code,'f',lambda c:c.replace(co_exceptiontable=b'')),'refused')
        def shorten(c):
            entries=bytecode.table_parse(c.co_exceptiontable)
            first=min(range(len(entries)),key=lambda i:entries[i][0])
            assert entries[first][1]-entries[first][0]>2
            entries[first][0]+=2
            return c.replace(co_exceptiontable=bytecode.table_build(entries))
        run('effect_outside_coverage',support.rebuild(code,'f',shorten),'refused')
    if sys.version_info[:2]==(3,12):
        # A system-library input is black-box compiler data, never imported.
        # The merged ordinary/protected rules first exposed this acceptance.
        path=Path(sysconfig.get_path('stdlib'))/'xml/etree/ElementTree.py'
        code=compile(path.read_bytes(),'xml/etree/ElementTree.py','exec',dont_inherit=True,optimize=0)
        row=run('stdlib_shared_conditional_tail',code,'refused')
        body=next(o for o in row['unit']['code_objects'] if o['qualified_name']=='XMLParser._default')
        if body['outcome']!='fallback' or 'shared effectful tail' not in body['reason']:
            row['errors'].append('conditional shared-tail guard missing');failures.append(row['name'])
    (a.work/'summary.json').write_text(json.dumps(dict(rows=rows,failures=failures),indent=2)+'\n')
    print('cases',len(rows),'failures',failures)
    return int(bool(failures) and not a.observe)
if __name__=='__main__':raise SystemExit(main())

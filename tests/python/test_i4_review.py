# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only integration review witnesses and compiler controls."""
import argparse, dis, importlib.util, json, marshal, subprocess, sys, types
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import compare_code as oracle
import test_proof_gaps as bc

def build_cases():
    minor=sys.version_info[1]; cases=[]
    def add(name,source,change=None,equivalent=False):
        code=compile(source,'<i4-review>','exec',dont_inherit=True,optimize=0)
        cases.append((name+'_control',code,True))
        if change:cases.append((name,change(code),equivalent))
    if minor==13:
        def guarded(code):
            def change(body):
                rows=bc.decode(body)
                handler=next(r['offset'] for r in rows if r['name']=='PUSH_EXC_INFO')
                tests=[r for r in rows if r['name']=='POP_JUMP_IF_FALSE' and r['offset']<handler]
                test=tests[-1];test['name']='POP_JUMP_IF_NONE'
                # Preserve all offsets, cache widths and table coverage.
                assert bc.caches(dis.opmap['POP_JUMP_IF_NONE'])==bc.caches(dis.opmap['POP_JUMP_IF_FALSE'])
                return bc.recode(body,rows)
            return bc.rebuild(code,'f',change)
        add('protected_bool_none','def f(a,b,c,d,emit):\n try:\n  if (a or b or c) and d:\n   emit(a)\n except LookupError:\n  emit(b)\n return c\n',guarded)
        def compare(code):
            def change(body):
                rows=bc.decode(body);r=next(r for r in rows if r['name']=='COMPARE_OP');r['arg']|=16
                return bc.recode(body,rows)
            return bc.rebuild(code,'f',change)
        add('value_bool_none','def f(consume,a,b,c,x,y):\n return consume(a if c and (x < y) is not None else b)\n',compare)
        def unfused_tail(code):
            def change(body):
                rows=bc.decode(body)
                at=next(i for i in reversed(range(len(rows))) if rows[i]['name']=='LOAD_FAST_LOAD_FAST')
                arg=rows[at]['arg']
                for row in rows:
                    if row['target'] is not None and row['target']>at:row['target']+=1
                rows[at:at+1]=[bc.ins('LOAD_FAST',arg>>4),bc.ins('LOAD_FAST',arg&15)]
                return bc.recode(body,rows)
            return bc.rebuild(code,'f',change)
        add('fused_tail','def f(consume,a,b,c,d,e):\n return consume((a if c else b if d else e)+d)\n',unfused_tail,True)
    if minor==11:
        def protected_latch(code):
            def change(body):
                rows=bc.decode(body)
                header=next(i for i,r in enumerate(rows) if r['name']=='FOR_ITER')
                handler=next(r['offset'] for r in rows if r['name']=='PUSH_EXC_INFO')
                test=[r for r in rows if r['name']=='POP_JUMP_FORWARD_IF_FALSE' and r['offset']<handler][-1]
                test['name']='POP_JUMP_BACKWARD_IF_FALSE';test['target']=header
                return bc.recode(body,rows)
            return bc.rebuild(code,'f',change)
        add('protected_latch_release','def f(xs,a,b,c,d,emit):\n for x in xs:\n  try:\n   if (a or b or c) and d:\n    emit(x)\n  except LookupError:\n   emit(a)\n',protected_latch)
        for condition in ['x','x is not None']:
            def uninterruptible(code):
                def change(body):
                    rows=bc.decode(body);r=next(r for r in reversed(rows) if r['name']=='JUMP_BACKWARD');r['name']='JUMP_BACKWARD_NO_INTERRUPT'
                    return bc.recode(body,rows)
                return bc.rebuild(code,'<listcomp>',change)
            add('child_no_interrupt_'+('none' if 'None' in condition else 'truth'),
                'def f(xs):\n return [x for x in xs if '+condition+']\n',uninterruptible)
    if minor in (10,11,12):
        for layout in ['[x for x in y if g(x)\n if x > 1 if x > 1]',
                       '[x for x in y if g(x)\n if x > 1\n if x > 1]']:
            add('filter_layout_'+str(len(cases)),'def f(y,g):\n return '+layout+'\n')
    if minor in (10,11):
        def positive_stub(code):
            def change(body):
                rows=bc.decode(body)
                test=next(r for r in rows if r['name'].endswith('IF_FALSE'))
                test['name']=test['name'].replace('IF_FALSE','IF_TRUE')
                return bc.recode(body,rows)
            return bc.rebuild(code,'f',change)
        add('positive_stub','def f(xs,z,g):\n for x in xs:\n  if x is z:\n   continue\n  g(x)\n',positive_stub)
    if 10<=minor<=14:
        if minor<=13:
            for operation in ['is','in']:
                def negative_compare(code):
                    def change(body):
                        rows=bc.decode(body)
                        test=next(r for r in rows if 'POP_JUMP' in r['name'] and r['name'].endswith(('IF_FALSE','IF_TRUE')))
                        test['name']=test['name'].replace('IF_FALSE','IF_TRUE') if test['name'].endswith('IF_FALSE') else test['name'].replace('IF_TRUE','IF_FALSE')
                        return bc.recode(body,rows)
                    return bc.rebuild(code,'<listcomp>',change) if minor<12 else bc.rebuild(code,'f',change)
                add('filter_negation_'+operation,'def f(xs,marker):\n return [x for x in xs if x '+operation+' marker]\n',negative_compare)
                add('or_filter_negation_'+operation,'def f(xs,marker):\n return [x for x in xs if x '+operation+' marker or x]\n',negative_compare)
        for exit in ['break','continue']:
            for predicate in ['x','p','p(x)']:
                for tail in ['', '   p(x)\n','  p(x)\n',' p(xs)\n']:
                    add('manager_'+exit+'_'+str(len(cases)),
                        'def f(xs,m,p):\n for x in xs:\n  with m:\n   if '+predicate+':\n    '+exit+'\n'+tail)
        add('probe_commit','def f(consume,a,b,c,d,e):\n if a:\n  return None\n else:\n  value=consume((b if c else d if e else a)+d)\n  consume(value)\n  return value\n')
        add('positive_identity','def f(xs,z,g):\n for x in xs:\n  if x is z:\n   g(x)\n')
    if minor in (12,13):
        add('managed_negated','def f(m,a,b):\n with m:\n  while not a():\n   b()\n')
        def gap(code):
            def change(body):
                entries=bc.table_parse(body.co_exceptiontable);rows=bc.decode(body)
                jump=next(r for r in rows if r['name']=='JUMP_FORWARD' and any(e[0]<=r['offset']<e[1] and e[4] for e in entries))
                result=[]
                for a,b,t,d,l in entries:
                    if a<=jump['offset'] and jump['end']<=b and l:
                        if a<jump['offset']:result.append([a,jump['offset'],t,d,l])
                        if jump['end']<b:result.append([jump['end'],b,t,d,l])
                    else:result.append([a,b,t,d,l])
                return body.replace(co_exceptiontable=bc.table_build(result))
            return bc.rebuild(code,'f',change)
        add('with_forward_gap','def f(m,a,b,c):\n with m:\n  if a:\n   b()\n  else:\n   c()\n',gap)
    return cases

def main():
    p=argparse.ArgumentParser();p.add_argument('--driver',type=Path,required=True);p.add_argument('--work',type=Path,required=True);p.add_argument('--observe',action='store_true');a=p.parse_args();a.work.mkdir(parents=True,exist_ok=True)
    rows=[]
    for name,code,control in build_cases():
        pyc=a.work/(name+'.pyc');output=a.work/(name+'.py')
        pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
        proc=subprocess.run([str(a.driver.resolve()),str(pyc),str(output)],capture_output=True,timeout=60,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        assert proc.returncode in (0,2),(name,proc.returncode,proc.stderr)
        unit=json.loads(proc.stdout)
        result=oracle.compare_paths(pyc,output,unit=unit) if unit['structured'] else dict(status='incomplete',code_objects=[])
        compile(output.read_bytes(),'<output>','exec',dont_inherit=True,optimize=0)
        errors=[]
        if result['status'] not in ('verified','incomplete'):errors.append('comparison')
        if unit['structured']!=sum(o['status']=='verified' for o in result['code_objects']):errors.append('unverified structured')
        if unit['failed']:errors.append('validation failure')
        full = name.startswith(('protected_bool_none_', 'value_bool_none_', 'child_no_interrupt_', 'positive_stub_'))
        full = full or (name.startswith('filter_layout_') and sys.version_info[1] in (10,11))
        full = full or name in ('positive_identity_control','with_forward_gap_control')
        full = full or (name=='managed_negated_control' and sys.version_info[1]==13)
        full = full or name.startswith('fused_tail')
        if any(o['outcome']=='fallback' and not o['reason'] for o in unit['code_objects']):errors.append('unnamed fallback')
        if control and full and not unit['complete']:errors.append('compiler control lost recovery')
        if not control and not any(o['outcome']=='fallback' and o['reason'] for o in unit['code_objects']):errors.append('missing named fallback')
        row=dict(name=name,control=control,unit=unit,comparison=result,errors=errors);rows.append(row)
        (a.work/(name+'.json')).write_text(json.dumps(row,indent=2)+'\n')
        print(name,result['status'],unit['structured'],errors,flush=True)
    (a.work/'summary.json').write_text(json.dumps(rows,indent=2)+'\n')
    assert a.observe or not any(r['errors'] for r in rows),[r['name'] for r in rows if r['errors']]
if __name__=='__main__':main()

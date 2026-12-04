# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original 2.7 probes, compiled and compared without execution."""
import argparse, imp, io, json, marshal, os, struct, subprocess, sys, types
p=argparse.ArgumentParser();p.add_argument('--driver',required=True);p.add_argument('--work',required=True);p.add_argument('--harness')  # Accepted for compatibility with older configurations.
args=p.parse_args();sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import compare_code as oracle
if not os.path.isdir(args.work): os.makedirs(args.work)
sources = {
 'calls': 'def f(fn,a,b,va,kw):\n fn(a,b)\n fn(a,x=b)\n fn(a,*va)\n fn(a,**kw)\n return fn(a,x=b,*va,**kw)\n',
 'maps': 'def f(fn,g,a,b):\n return {fn():g(),a:b}\n',
 'slices': 'def f(a,i,j,z):\n a[:]\n a[i:]\n a[:j]\n a[i:j]\n a[:] = z\n a[i:] = z\n a[:j] = z\n a[i:j] = z\n del a[:]\n del a[i:]\n del a[:j]\n del a[i:j]\n return a[i:j:z]\n',
 'augmented': 'def f(a,i,j,z):\n a[i] += z\n a[:] += z\n a[i:] += z\n a[:j] += z\n a[i:j] += z\n a.x += z\n return a\n',
 'prints': 'def f(a,b,d):\n print\n print a,b\n print a,b,\n print >>d\n print >>d,a,b\n print >>d,a,b,\n',
 'execs': 'def f(s,g,l):\n exec s\n exec s in g\n exec s in g,l\n',
 'raises': 'def a(E):\n raise E\ndef b(E,v):\n raise E,v\ndef c(E,v,t):\n raise E,v,t\ndef d():\n raise\n',
 'operators': 'def f(a,b):\n a /= b\n return (`a`,a/b,a//b,a<>b,a is b,a not in b)\n',
 'imports': 'import alpha.beta as c\nimport alpha.beta\nfrom alpha import beta as b, gamma\nfrom . import delta\nfrom ..alpha import epsilon as z\n',
 'literals': '"module doc"\ndef f():\n "function doc"\n return (b"\\x80\\xff",u"\\u00e9",1L,-9L,123456789012345678901234567890L,-0.0)\n',
 'futures': '"doc"\nfrom __future__ import division,absolute_import,with_statement,print_function,unicode_literals\ndef f(a,b):\n print(a,b)\n return (a/b,b"b",u"u",1L)\n',
 'classes': 'class A(object):\n "class doc"\n x=2\n def f(self,a=3):\n  return self.x+a\n',
 'assignments': 'def f(a):\n x=y=a()\n p,q=a()\n x+=p\n del q\n return x,y\n',
 'signature': 'def f(a=2,*va,**kw):\n return a,va,kw\n',
 'exec_none': 'def f(s):\n exec s in None\n',
 'identifiers': 'def f(nonlocal,async,await):\n True=nonlocal\n False=async\n return True,False,await\n',
 'many_defaults': 'def f('+','.join('a%d=%d'%(i,i) for i in range(20))+'):\n return a19\n',
 'line_delta': 'x=1\n'+'\n'*300+'y=2\n',
 'fallback': 'def f(x):\n try:\n  return x\n except E:\n  return None\ndef g(a):\n return a+2\n',
 # Module and class docstrings precede global declarations.
 'global_doc': '"module doc"\nglobal g\ng = 1\nclass C:\n "class doc"\n global h\n h = 2\n',
 # A 255-byte line delta skips the peephole pass; the output must reproduce it.
 'unoptimized': 'x = (1, 2)\n' + '\n' * 300 + 'y = ()\nz = 3\n',
 'unoptimized_class': 'class C:\n a = (1, 2)\n' + '\n' * 300 + ' b = 3\n',
 # K62: original multiline displays retain proved internal line markers.
 'long_display': 'class C:\n u = [' + ',\n  '.join("('option%d', None, '%s')" % (i, 'x' * 20) for i in range(40)) + ']\n b = 1\n',
 # A folded constant expression needs more stack than its printed constant.
 'folded_depth': 'from __future__ import division\ndef f():\n return (1.0, 3.0, 1.0 / 3.0)\ndef g():\n return (1, 2)\n',
}
# Expected refusals: (minimum structured objects, required reason substring).
INCOMPLETE = {'folded_depth': (2, 'stack depth')}
rows=[]
for key,source in sorted(sources.items()):
    original=os.path.join(args.work,key+'.pyc');output=os.path.join(args.work,key+'.out.py')
    co=compile(source,key+'.py','exec',0,True)
    with open(original,'wb') as stream:stream.write(imp.get_magic()+struct.pack('<I',0)+marshal.dumps(co))
    run=subprocess.Popen([args.driver,original,output],stdout=subprocess.PIPE,stderr=subprocess.PIPE,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    stdout,stderr=run.communicate()
    if run.returncode not in (0,2): raise AssertionError((key,run.returncode,stderr))
    unit=json.loads(stdout);result=oracle.compare_paths(original,output,unit=unit)
    result['module_verified']=result['status']=='verified'
    result['verified_objects']=sum(row['status']=='verified' for row in result.get('code_objects',[]))
    with io.open(os.path.join(args.work,key+'.json'),'w',encoding='utf-8') as stream:stream.write(unicode(json.dumps(dict(unit=unit,oracle=result),indent=2)))
    if result['status']=='does_not_compile' or result.get('verified_objects',0)!=unit['structured']:
        raise AssertionError((key,result))
    if key not in INCOMPLETE and not result['module_verified']: raise AssertionError((key,result,unit))
    if key in INCOMPLETE:
        minimum,why=INCOMPLETE[key]
        if unit['complete'] or unit['structured']<minimum: raise AssertionError((key,unit))
        if why and not any(why in o['reason'] for o in unit['code_objects']): raise AssertionError((key,unit))
    rows.append(dict(name=key,structured=unit['structured'],complete=unit['complete']))
base=compile('x=1\n','<malformed>','exec',0,True)
def changed(code=None,lines=None,flags=None):
    return types.CodeType(base.co_argcount,base.co_nlocals,base.co_stacksize,base.co_flags if flags is None else flags,
        base.co_code if code is None else code,base.co_consts,base.co_names,base.co_varnames,base.co_filename,base.co_name,
        base.co_firstlineno,base.co_lnotab if lines is None else lines,base.co_freevars,base.co_cellvars)
malformed=[changed(code='\xff'),changed(code='\x64\x00'),changed(code='\x71\x02\x00\x53'),
    changed(code='\x01\x53'),changed(code='\x64\xff\xff\x53'),changed(lines='\x00'),changed(flags=base.co_flags|0x800000)]
for i,co in enumerate(malformed):
    original=os.path.join(args.work,'malformed%d.pyc'%i);output=os.path.join(args.work,'malformed%d.out.py'%i)
    with open(original,'wb') as stream:stream.write(imp.get_magic()+struct.pack('<I',0)+marshal.dumps(co))
    run=subprocess.Popen([args.driver,original,output],stdout=subprocess.PIPE,stderr=subprocess.PIPE,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    stdout,stderr=run.communicate()
    if run.returncode not in (0,1,2):raise AssertionError(('malformed crash',i,run.returncode,stderr))
    if run.returncode in (0,2):
        unit=json.loads(stdout)
        if unit['structured']:raise AssertionError(('malformed structured',i,unit))
        with open(output,'rb') as stream:compile(stream.read(),'<output>','exec',0,True)
print(json.dumps(dict(fixtures=rows,count=len(rows),malformed=len(malformed),policy='compile and strict comparison only')))

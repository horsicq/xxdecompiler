# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Independent tests for the release-extended strict comparator and syntax gate."""
import argparse
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
import compare_code as oracle

def main():
 p=argparse.ArgumentParser(description=__doc__); p.add_argument('--work',type=Path,required=True); a=p.parse_args()
 a.work.mkdir(parents=True,exist_ok=True)
 pairs=[('constant','x = 1\n','x = 2\n'),('order','a = b = produce()\n','b = a = produce()\n'),
        ('keyword','print(x, end="")\n','print(x, sep="")\n'),('default','def probe(x=1):\n return x\n','def probe(x=2):\n return x\n'),
        ('kind','x = True\n','x = 1\n'),('effect','a = b = produce()\n','a = produce()\nb = produce()\n')]
 rows=[]
 for name,source,changed in pairs:
  code=compile(source,name,'exec',dont_inherit=True,optimize=0)
  pyc=a.work/(name+'.pyc'); out=a.work/(name+'.py')
  pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(8 if sys.version_info.minor==6 else 12)+marshal.dumps(code))
  out.write_text(source,encoding='utf-8'); assert oracle.compare_paths(pyc,out)['status']=='verified'
  out.write_text(changed,encoding='utf-8'); assert oracle.compare_paths(pyc,out)['status']=='mismatch'
  out.write_text('def broken(:\n',encoding='utf-8'); assert oracle.compare_paths(pyc,out)['status']=='does_not_compile'
  proc=subprocess.run([sys.executable,'-I','-B',str(Path(oracle.__file__).resolve()),'--original',str(pyc),'--source',str(out),'--json'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=15)
  assert proc.returncode==1 and json.loads(proc.stdout.decode())['status']=='does_not_compile',proc.stderr
  rows.append(name)
 (a.work/'report.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),identities=len(rows),mutations=len(rows),syntax_failures=len(rows),cli_syntax_failures=len(rows)),indent=2)+'\n',encoding='utf-8')
 print('strict comparator:',len(rows),'identities, mutations, syntax failures and CLI syntax failures passed')
if __name__=='__main__': main()

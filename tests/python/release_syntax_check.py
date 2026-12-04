# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Bounded matching-interpreter syntax check; source is never executed."""
import argparse
import importlib.util
import json
from pathlib import Path
import sys

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--fingerprint',action='store_true')
 p.add_argument('--source',type=Path); p.add_argument('--result',type=Path)
 a=p.parse_args()
 if a.fingerprint:
  print(json.dumps(dict(implementation=sys.implementation.name,release=sys.version.split()[0],magic=importlib.util.MAGIC_NUMBER.hex(),executable=sys.executable))); return 0
 if not a.source or not a.result: p.error('require --source and --result')
 with a.source.open('rb') as f: data=f.read(16*1024*1024+1)
 try:
  if len(data)>16*1024*1024: raise ValueError('source size limit')
  compile(data,'<release-syntax-check>','exec',dont_inherit=True,optimize=0)
 except (SyntaxError,ValueError,TypeError,OverflowError,MemoryError,RecursionError,SystemError) as exc:
  result=dict(status='does_not_compile',reason=str(exc))
 else: result=dict(status='parses',reason=None)
 a.result.write_text(json.dumps(result)+'\n',encoding='utf-8')
 return 0
if __name__=='__main__': sys.exit(main())

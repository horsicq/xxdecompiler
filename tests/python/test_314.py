# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original CPython 3.14 compile-only recovery and syntax regression gate."""
import argparse
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import warnings
sys.path.insert(0,str(Path(__file__).parent))
import compare_code as oracle

def boundary_checks(driver, work):
 src = "def signature(a, /, b, *args, key=1, **kwargs):\n    return a, b, args, key, kwargs\n"
 code = compile(src, "boundaries.py", "exec", dont_inherit=True, optimize=0)
 data = importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code)
 pattern = bytes((5, 0, 0, 0, 0x22, 0x26, 0x24, 0x2a, 0x2c))
 assert data.count(pattern) == 1, "parameter-kind probe layout changed"
 begin = data.index(pattern) + 4
 cases = []
 for index, value in ((0, 0x26), (1, 0x24), (3, 0x22), (4, 0x20), (0, 0x23)):
  changed = bytearray(data)
  changed[begin + index] = value
  cases.append(("kind-%d-%d" % (index, value), bytes(changed)))
 changed = bytearray(data)
 changed[33:37] = (1 << 28).to_bytes(4, "little")
 cases.append(("unknown-flags", bytes(changed)))
 cases.extend(("truncated-%d" % n, data[:n]) for n in (0, 16, len(data) - 1))
 for name, payload in cases:
  pyc = work / (name + ".pyc")
  pyc.write_bytes(payload)
  proc = subprocess.run([str(driver.resolve()), str(pyc), str(work / (name + ".py"))], capture_output=True, timeout=10)
  assert proc.returncode in (1, 2), (name, proc.returncode, proc.stderr)
  if proc.returncode == 1:
   assert proc.stderr.startswith((b"open:", b"unit:")), (name, proc.stderr)
  else:
   unit = json.loads(proc.stdout)
   assert unit["failed"] and not unit["complete"], (name, unit)
 ann_module = compile("def typed(value: A) -> B:\n    return value\n", "annotation-fields.py", "exec", dont_inherit=True)
 ann = next(c for c in ann_module.co_consts if hasattr(c, "co_name") and c.co_name == "__annotate__")
 for bit in (0x4000000, 0x8000000):
  assert oracle.Comparator().code(ann, ann.replace(co_flags=ann.co_flags ^ bit)) is not None
 changed = ann.replace(co_names=tuple("changed" if n == "A" else n for n in ann.co_names))
 assert oracle.Comparator().code(ann, changed) is not None
 try:
  oracle.canonical(ann.replace(co_linetable=b""))
 except oracle.InvalidCode:
  pass
 else:
  raise AssertionError("truncated annotation location table was accepted")
 return dict(native_malformed_cases=len(cases), comparator_mutations=4, borrow_refusals=borrow_refusals(driver, work))


# Hidden 3.14 compiler structure visible only through LOAD_FAST_BORROW flags:
# a duplicated ternary return join, a same-line loop body superinstruction and
# a multi-line comprehension. Each must refuse, never print plausible source.
# K91 recovers the ternary return join and the comprehension clause line break
# (borrow checks in xxdecompiler_python_k91.c / borrow314.c); those two must now
# verify under the strict comparator, the same-line body must still refuse.
REFUSALS = {
 "same_line_body": "def count(items):\n    total = 0\n    for item in items: total = total + 1\n    return total\n",
}
K91_RECOVERED = {
 "ternary_return": "def pick(a, b, c):\n    return b if a else c\n",
 "multi_line_comprehension": "def names(items):\n    return [item[:-3] for item in items if\n            item.endswith('.py')]\n",
}


def borrow_refusals(driver, work):
 for name, src in K91_RECOVERED.items():
  code = compile(src, name + ".py", "exec", dont_inherit=True, optimize=0)
  pyc = work / (name + ".pyc")
  pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code))
  proc = subprocess.run([str(driver.resolve()), str(pyc), str(work / (name + ".py"))], capture_output=True, timeout=10)
  assert proc.returncode == 0, (name, proc.returncode, proc.stderr)
  unit = json.loads(proc.stdout)
  result = oracle.compare_paths(pyc, work / (name + ".py"), unit=unit)
  assert unit["complete"] and result["status"] == "verified", (name, unit, result)
 for name, src in REFUSALS.items():
  code = compile(src, name + ".py", "exec", dont_inherit=True, optimize=0)
  pyc = work / (name + ".pyc")
  pyc.write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code))
  proc = subprocess.run([str(driver.resolve()), str(pyc), str(work / (name + ".py"))], capture_output=True, timeout=10)
  assert proc.returncode == 2, (name, proc.returncode, proc.stderr)
  unit = json.loads(proc.stdout)
  reasons = [o["reason"] for o in unit["code_objects"] if o["outcome"] != "structured"]
  assert any(r.startswith("3.14 borrowed-load flags") for r in reasons), (name, reasons)
 return len(REFUSALS)


def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--driver',type=Path,required=True)
 p.add_argument('--work',type=Path,required=True)
 p.add_argument('--update-snapshots',action='store_true')
 a=p.parse_args()
 assert sys.implementation.name=='cpython' and sys.version_info[:2]==(3,14)
 a.work.mkdir(parents=True,exist_ok=True)
 root=Path(__file__).parent/'py314'
 expected=root/'expected';expected.mkdir(exist_ok=True)
 rows=[]
 for src in sorted((root/'fixtures').glob('*.py')):
  with warnings.catch_warnings(record=True) as caught:
   warnings.simplefilter('always')
   code=compile(src.read_bytes(),src.name,'exec',dont_inherit=True,optimize=0)
  pyc=a.work/src.with_suffix('.pyc').name;out=a.work/src.name
  pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code))
  proc=subprocess.run([str(a.driver.resolve()),str(pyc),str(out)],capture_output=True,timeout=60)
  (a.work/(src.stem+'.stderr')).write_bytes(proc.stderr)
  unit=json.loads(proc.stdout)
  (a.work/(src.stem+'.unit.json')).write_text(json.dumps(unit,indent=2)+'\n')
  result=oracle.compare_paths(pyc,out,unit=unit)
  (a.work/(src.stem+'.compare.json')).write_text(json.dumps(result,indent=2)+'\n')
  row=dict(fixture=src.name,unit={k:unit[k] for k in ('complete','structured','fallback','failed')},
   status=result['status'],reason=result.get('reason'),warnings=[str(w.message) for w in caught])
  snapshot=expected/src.name
  if a.update_snapshots:snapshot.write_bytes(out.read_bytes())
  row['snapshot']=snapshot.exists() and snapshot.read_bytes()==out.read_bytes()
  rows.append(row)
  print(json.dumps(row),flush=True)
 checks=boundary_checks(a.driver,a.work)
 print(json.dumps(checks),flush=True)
 (a.work/'summary.json').write_text(json.dumps(dict(interpreter=oracle.fingerprint(),checks=checks,rows=rows),indent=2)+'\n')
 return int(any(r['status']!='verified' or not r['unit']['complete'] or not r['snapshot'] for r in rows))
if __name__=='__main__':raise SystemExit(main())

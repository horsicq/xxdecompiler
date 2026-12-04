# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Compile-only largest-stdlib selection, limit probes, Windows process measurements."""
import argparse
import ctypes
from ctypes import wintypes
import hashlib
import importlib.util
import json
import marshal
from pathlib import Path
import subprocess
import sys
import sysconfig
import time


def worker(work):
    work.mkdir(parents=True,exist_ok=True)
    root=Path(sysconfig.get_path('stdlib'))
    largest=None;compiled=0;invalid=[]
    for path in sorted(root.rglob('*.py')):
        if 'site-packages' in path.parts or '__pycache__' in path.parts:continue
        relative=path.relative_to(root).as_posix()
        try:
            code=compile(path.read_bytes(),relative,'exec',dont_inherit=True,optimize=0)
            data=importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(code)
        except (SyntaxError,UnicodeError) as exc:
            invalid.append({'path':relative,'reason':str(exc)});continue
        compiled+=1
        if largest is None or len(data)>len(largest[1]):largest=(relative,data)
    (work/'largest.pyc').write_bytes(largest[1])
    large_code=compile('value = '+repr('q'*(3*1024*1024))+'\n','<own-3MiB-constant>','exec',dont_inherit=True)
    (work/'constant-3MiB.pyc').write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(large_code))
    tiny=compile('value = 1\n','<limit-fixture>','exec',dont_inherit=True)
    (work/'tiny.pyc').write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(tiny))
    # An exponential shared constant graph, without executing any input.
    value=(1,)
    for _ in range(28):value=(value,value)
    graph=tiny.replace(co_consts=(value,None))
    (work/'shared-graph.pyc').write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(graph))
    nodes=tuple(tuple(range(k*110000,(k+1)*110000)) for k in range(4))
    (work/'node-limit.pyc').write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(tiny.replace(co_consts=(nodes,None))))
    deep=''.join('    '*i+'def f'+str(i)+'():\n' for i in range(70))+'    '*70+'return 1\n'
    (work/'deep.pyc').write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(compile(deep,'<deep>','exec',dont_inherit=True)))
    result={'release':sys.version,'magic':importlib.util.MAGIC_NUMBER.hex(),'compiled_stdlib_modules':compiled,'input_syntax_failures':invalid,
            'largest':largest[0],'largest_input_bytes':len(largest[1])}
    (work/'selection.json').write_text(json.dumps(result,indent=2)+'\n')


class Counters(ctypes.Structure):
    _fields_=[('cb',wintypes.DWORD),('PageFaultCount',wintypes.DWORD),('PeakWorkingSetSize',ctypes.c_size_t),
              ('WorkingSetSize',ctypes.c_size_t),('QuotaPeakPagedPoolUsage',ctypes.c_size_t),('QuotaPagedPoolUsage',ctypes.c_size_t),
              ('QuotaPeakNonPagedPoolUsage',ctypes.c_size_t),('QuotaNonPagedPoolUsage',ctypes.c_size_t),
              ('PagefileUsage',ctypes.c_size_t),('PeakPagefileUsage',ctypes.c_size_t)]


def measure(command,log):
    # Failed requests must not leave an earlier probe's source as evidence.
    if '--output' in command:
        previous = Path(command[command.index('--output') + 1])
        if previous.exists(): previous.unlink()
    started=time.perf_counter()
    with log.open('wb') as stream:
        proc=subprocess.Popen([str(a) for a in command],stdout=stream,stderr=subprocess.STDOUT,
                              creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        proc.wait(timeout=30)
        seconds=time.perf_counter()-started
        counters=Counters();counters.cb=ctypes.sizeof(counters)
        dll=ctypes.WinDLL('psapi',use_last_error=True)
        dll.GetProcessMemoryInfo.argtypes=[wintypes.HANDLE,ctypes.POINTER(Counters),wintypes.DWORD]
        dll.GetProcessMemoryInfo.restype=wintypes.BOOL
        if not dll.GetProcessMemoryInfo(wintypes.HANDLE(int(proc._handle)),ctypes.byref(counters),ctypes.sizeof(counters)):
            raise ctypes.WinError(ctypes.get_last_error())
    return {'command':[str(a) for a in command],'exit':proc.returncode,'seconds':round(seconds,6),
            'peak_working_set_bytes':counters.PeakWorkingSetSize,'peak_pagefile_bytes':counters.PeakPagefileUsage}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--console',type=Path)
    p.add_argument('--python',action='append',default=[])
    p.add_argument('--work',required=True,type=Path)
    p.add_argument('--worker',action='store_true')
    args=p.parse_args();args.work=args.work.resolve()
    if args.worker:worker(args.work);return 0
    args.console=args.console.resolve();args.work.mkdir(parents=True,exist_ok=True)
    rows=[]
    for index,python in enumerate(args.python):
        folder=args.work/str(index);folder.mkdir(parents=True,exist_ok=True)
        subprocess.run([python,'-I','-B',str(Path(__file__).resolve()),'--worker','--work',str(folder)],check=True,timeout=180,
                       creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        selection=json.loads((folder/'selection.json').read_text())
        release='.'.join(selection['release'].split()[0].split('.')[:2])
        for stem in ('largest','constant-3MiB','tiny','shared-graph','deep','node-limit'):
            input_path=folder/(stem+'.pyc');output=folder/(stem+'.py')
            row=measure([args.console,input_path,'--output',output,'--report'],folder/(stem+'.log'))
            row.update(release=release,case=stem,input_bytes=input_path.stat().st_size,input_sha256=hashlib.sha256(input_path.read_bytes()).hexdigest(),
                       output_bytes=output.stat().st_size if output.exists() else 0)
            if stem=='largest':row.update(selection=selection)
            if row['exit'] not in (0,1,2):raise AssertionError('crash: '+str(row))
            rows.append(row)
        for name,options in [('output-limit',['--max-output','8']),('work-limit',['--max-instructions','1']),
                             ('omission',['--max-literal','128']),('output-hard-cap',['--max-output',str(256*1024*1024+1)]),
                             ('work-hard-cap',['--max-instructions',str(64*1024*1024+1)])]:
            source=folder/('constant-3MiB.pyc' if name=='omission' else 'tiny.pyc')
            row=measure([args.console,source,'--output',folder/(name+'.py'),'--report',*options],folder/(name+'.log'))
            row.update(release=release,case=name,input_bytes=source.stat().st_size)
            if row['exit']!=(2 if name=='omission' else 1):raise AssertionError('limit did not fail closed: '+str(row))
            rows.append(row)
    report={'measurements':rows,'notes':'One process per case, including startup/open/print/write. Input is never executed. Peaks are observations, not upper bounds.'}
    (args.work/'measurements.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({'cases':len(rows),'largest':[r for r in rows if r['case']=='largest']}))
    return 0


if __name__=='__main__':raise SystemExit(main())

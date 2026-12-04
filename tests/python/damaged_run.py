# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Run our native frontends on damaged pyc files with time and memory limits.

Input: a folder written by damaged_pyc.py (files + manifest.json). Every file is
given to our own executables only: the library source driver (structured path),
the legacy per-method driver (raw path) and optionally the console. Each process
runs in a Windows job object with a process memory limit; wall time is bounded.
The matching CPython release (3.6-3.13) is used only to compile emitted source and
to run the strict compile-only comparator (damaged_oracle.py). Nothing read or
written here is executed or imported.

Abnormal results ("findings"): a crash (exit code outside the documented set), a
sanitizer report, a timeout, memory above the reporting threshold, structured
objects that the comparator does not verify against the damaged file ("unsound"),
emitted text that does not compile, and console/library source differences.
"""
import argparse
import collections
import concurrent.futures
import ctypes
import hashlib
import json
import os
from pathlib import Path
import queue
import shutil
import subprocess
import sys
import threading
import time

WINDOWS = os.name == 'nt'
CREATE_SUSPENDED = 0x4
CREATE_NO_WINDOW = 0x08000000

if WINDOWS:
    from ctypes import wintypes

    class _IO(ctypes.Structure):
        _fields_ = [(n, ctypes.c_ulonglong) for n in ('r', 'w', 'o', 'rb', 'wb', 'ob')]

    class _BASIC(ctypes.Structure):
        _fields_ = [('PerProcessUserTimeLimit', ctypes.c_longlong), ('PerJobUserTimeLimit', ctypes.c_longlong),
                    ('LimitFlags', wintypes.DWORD), ('MinimumWorkingSetSize', ctypes.c_size_t),
                    ('MaximumWorkingSetSize', ctypes.c_size_t), ('ActiveProcessLimit', wintypes.DWORD),
                    ('Affinity', ctypes.c_size_t), ('PriorityClass', wintypes.DWORD), ('SchedulingClass', wintypes.DWORD)]

    class _EXTENDED(ctypes.Structure):
        _fields_ = [('Basic', _BASIC), ('Io', _IO), ('ProcessMemoryLimit', ctypes.c_size_t),
                    ('JobMemoryLimit', ctypes.c_size_t), ('PeakProcessMemoryUsed', ctypes.c_size_t),
                    ('PeakJobMemoryUsed', ctypes.c_size_t)]

    _k32 = ctypes.WinDLL('kernel32', use_last_error=True)
    _ntdll = ctypes.WinDLL('ntdll')
    _k32.CreateJobObjectW.restype = wintypes.HANDLE
    _k32.CreateJobObjectW.argtypes = (ctypes.c_void_p, wintypes.LPCWSTR)
    _k32.SetInformationJobObject.argtypes = (wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD)
    _k32.QueryInformationJobObject.argtypes = (wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p)
    _k32.AssignProcessToJobObject.argtypes = (wintypes.HANDLE, wintypes.HANDLE)
    _k32.CloseHandle.argtypes = (wintypes.HANDLE,)
    _ntdll.NtResumeProcess.argtypes = (wintypes.HANDLE,)


def run_limited(command, timeout, memory_limit, env=None):
    """Run one process; returns (returncode or 'timeout', stdout, stderr, seconds, peak_bytes)."""
    started = time.monotonic()
    if not WINDOWS:
        proc = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
        try:
            out, err = proc.communicate(timeout=timeout)
            return proc.returncode, out, err, time.monotonic() - started, None
        except subprocess.TimeoutExpired:
            proc.kill()
            out, err = proc.communicate()
            return 'timeout', out, err, time.monotonic() - started, None
    job = _k32.CreateJobObjectW(None, None)
    if not job:
        raise OSError('CreateJobObject failed')
    try:
        info = _EXTENDED()
        info.Basic.LimitFlags = 0x100 | 0x2000  # PROCESS_MEMORY | KILL_ON_JOB_CLOSE
        info.ProcessMemoryLimit = memory_limit
        if not _k32.SetInformationJobObject(job, 9, ctypes.byref(info), ctypes.sizeof(info)):
            raise OSError('SetInformationJobObject failed')
        proc = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env,
                                creationflags=CREATE_SUSPENDED | CREATE_NO_WINDOW)
        try:
            if not _k32.AssignProcessToJobObject(job, int(proc._handle)):
                raise OSError('AssignProcessToJobObject failed')
        finally:
            _ntdll.NtResumeProcess(int(proc._handle))
        try:
            out, err = proc.communicate(timeout=timeout)
            code = proc.returncode
        except subprocess.TimeoutExpired:
            proc.kill()
            out, err = proc.communicate()
            code = 'timeout'
        seconds = time.monotonic() - started
        query = _EXTENDED()
        _k32.QueryInformationJobObject(job, 9, ctypes.byref(query), ctypes.sizeof(query), None)
        return code, out, err, seconds, int(query.PeakProcessMemoryUsed)
    finally:
        _k32.CloseHandle(job)


class Oracle:
    """One persistent compile-only oracle process per CPython release."""

    def __init__(self, python, script, timeout):
        self.python, self.script, self.timeout = python, script, timeout
        self.lock = threading.Lock()
        self.proc = None
        self.restarts = 0

    def _start(self):
        self.proc = subprocess.Popen([self.python, '-I', '-B', str(self.script)], stdin=subprocess.PIPE,
                                     stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                     creationflags=CREATE_NO_WINDOW if WINDOWS else 0)
        self.lines = queue.Queue()
        stream = self.proc.stdout

        def pump(q=self.lines):
            for line in stream:
                q.put(line)
            q.put(None)
        threading.Thread(target=pump, daemon=True).start()

    def ask(self, request):
        with self.lock:
            for _ in range(2):
                if self.proc is None or self.proc.poll() is not None:
                    self._start()
                try:
                    self.proc.stdin.write((json.dumps(request) + '\n').encode())
                    self.proc.stdin.flush()
                    line = self.lines.get(timeout=self.timeout)
                except (OSError, queue.Empty):
                    line = None
                if line:
                    return json.loads(line)
                self.restarts += 1
                try:
                    self.proc.kill()
                except OSError:
                    pass
                self.proc = None
            return dict(error='oracle failed twice')

    def close(self):
        if self.proc is not None:
            try:
                self.proc.stdin.close()
                self.proc.wait(timeout=10)
            except (OSError, subprocess.TimeoutExpired):
                self.proc.kill()


CRASH_TEXT = (b'AddressSanitizer', b'ERROR: LeakSanitizer', b'runtime error:')


def last_json(text):
    for line in reversed(text.decode('utf-8', 'replace').splitlines()):
        if line.startswith('{'):
            try:
                return json.loads(line)
            except ValueError:
                return None
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', required=True, type=Path)
    parser.add_argument('--work', required=True, type=Path)
    parser.add_argument('--source-driver', type=Path)
    parser.add_argument('--raw-driver', type=Path)
    parser.add_argument('--console', type=Path)
    parser.add_argument('--python', action='append', default=[], help='CPython executable used as compile-only oracle')
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--timeout', type=float, default=20.0)
    parser.add_argument('--memory-mb', type=int, default=1024, help='job object process memory limit')
    parser.add_argument('--report-mb', type=int, default=256, help='peak memory above this is reported')
    parser.add_argument('--slow-seconds', type=float, default=5.0, help='wall time above this is reported')
    parser.add_argument('--klass', action='append', help='only these mutation classes')
    parser.add_argument('--every', type=int, default=1, help='run every n-th unique case (deterministic)')
    parser.add_argument('--budget-seconds', type=float, default=0, help='stop starting new cases after this (0 = none)')
    parser.add_argument('--label', default='run')
    parser.add_argument('--no-oracle', action='store_true')
    parser.add_argument('--only-findings', type=Path, help='re-run only the cases with findings in an earlier results.json')
    args = parser.parse_args()
    if not 1 <= args.jobs <= 8:
        parser.error('1..8 jobs')
    manifest = json.loads((args.cases / 'manifest.json').read_text(encoding='utf-8'))
    tools = []
    if args.source_driver:
        tools.append(('source', lambda pyc, out: [str(args.source_driver.resolve()), str(pyc), str(out)], (0, 1, 2)))
    if args.raw_driver:
        tools.append(('raw', lambda pyc, out: [str(args.raw_driver.resolve()), str(pyc), '--source'], (0, 1)))
    if args.console:
        tools.append(('console', lambda pyc, out: [str(args.console.resolve()), str(pyc), '--syntax', 'source', '--report',
                                                   '--output', str(out)], (0, 1, 2)))
        tools.append(('console_raw', lambda pyc, out: [str(args.console.resolve()), str(pyc), '--report'], (0, 1, 2)))
    if not tools:
        parser.error('no executable given')
    script = Path(__file__).resolve().parent / 'damaged_oracle.py'
    oracles = {}
    if not args.no_oracle:
        for python in args.python:
            proc = subprocess.run([python, '-I', '-B', '-c', "import sys;print('%d.%d'%sys.version_info[:2])"],
                                  capture_output=True, timeout=60, creationflags=CREATE_NO_WINDOW if WINDOWS else 0)
            oracles[proc.stdout.decode().strip()] = Oracle(python, script, 120)
    args.work.mkdir(parents=True, exist_ok=True)
    findings_dir = args.work / 'findings'
    if findings_dir.exists():
        shutil.rmtree(findings_dir)
    findings_dir.mkdir()
    magics = manifest['summary'].get('magics', {})  # the file's magic decides the release it claims
    cases = [c for c in manifest['cases'] if not c['duplicate'] and (not args.klass or c['klass'] in args.klass)]
    if args.only_findings:
        earlier = json.loads(args.only_findings.read_text(encoding='utf-8'))
        wanted = {r['id'] for r in earlier['rows'] if r['findings']}
        cases = [c for c in cases if c['id'] in wanted]
    else:
        cases = cases[::max(1, args.every)]
    env = dict(os.environ)
    env['ASAN_OPTIONS'] = env.get('ASAN_OPTIONS', 'exitcode=86:detect_leaks=0')
    started = time.monotonic()
    slots = queue.Queue()
    for i in range(args.jobs):
        slot = args.work / ('slot%d' % i)
        slot.mkdir(exist_ok=True)
        slots.put(slot)

    def run_case(case):
        if args.budget_seconds and time.monotonic() - started > args.budget_seconds:
            return None
        slot = slots.get()
        try:
            pyc = slot / 'case.pyc'
            shutil.copyfile(args.cases / case['file'], pyc)
            row = dict(id=case['id'], file=case['file'], release=case['release'], klass=case['klass'], seed=case['seed'],
                       detail=case['detail'], tools={}, findings=[])
            sources = {}
            with open(pyc, 'rb') as stream:
                pyc_magic = stream.read(4).hex()
            for name, build, allowed in tools:
                out = slot / (name + '.py')
                if out.exists():
                    out.unlink()
                code, stdout, stderr, seconds, peak = run_limited(build(pyc, out), args.timeout, args.memory_mb << 20, env)
                item = dict(rc=code, seconds=round(seconds, 4), peak=peak)
                if any(text in stderr for text in CRASH_TEXT) or code == 86:
                    row['findings'].append(dict(kind='sanitizer', tool=name, text=stderr.decode('utf-8', 'replace')[:4000]))
                elif code == 'timeout':
                    row['findings'].append(dict(kind='timeout', tool=name))
                elif code not in allowed:
                    row['findings'].append(dict(kind='crash', tool=name, rc=code, rc_hex='%#x' % (code & 0xffffffff),
                                                stderr=stderr.decode('utf-8', 'replace')[:2000]))
                if peak is not None and peak > args.report_mb << 20:
                    row['findings'].append(dict(kind='memory', tool=name, peak=peak))
                if code != 'timeout' and seconds > args.slow_seconds:
                    row['findings'].append(dict(kind='slow', tool=name, seconds=round(seconds, 3)))
                if name in ('source', 'console') and code in (0, 2):
                    unit = json.loads(stdout) if name == 'source' else last_json(stdout)
                    item.update(structured=unit.get('structured') if unit else None, fallback=unit.get('fallback') if unit else None,
                                failed=unit.get('failed') if unit else None)
                    if out.exists():
                        sources[name] = (out.read_bytes(), unit)
                elif name in ('source', 'console'):
                    item['diagnostic'] = stderr.decode('utf-8', 'replace').strip()[-300:]
                row['tools'][name] = item
            if 'source' in sources and 'console' in sources and sources['source'][0] != sources['console'][0]:
                row['findings'].append(dict(kind='console_differs'))
            for name, (text, unit) in sources.items():
                if name == 'console' and 'source' in sources:
                    continue
                release = magics.get(pyc_magic, case['release'])
                oracle = oracles.get(release)
                if oracle is None:
                    if unit and unit.get('structured'):
                        row.setdefault('unchecked', []).append(name)
                    continue
                out = slot / (name + '.py')
                reply = oracle.ask(dict(pyc=str(pyc), source=str(out), unit=unit if unit and unit.get('structured') else None))
                row['tools'][name]['oracle'] = reply
                if reply.get('error'):
                    row['findings'].append(dict(kind='oracle_error', tool=name, text=reply['error']))
                    continue
                if reply.get('compiles') is False:
                    row['findings'].append(dict(kind='does_not_compile', tool=name, text=reply.get('compile_error')))
                if unit and unit.get('structured'):
                    verified = set(reply.get('verified') or ())
                    structured = reply.get('structured') or []
                    missing = [p for p in structured if p not in verified]
                    if not structured or missing or reply.get('status') not in ('verified', 'incomplete'):
                        row['findings'].append(dict(kind='unsound', tool=name, status=reply.get('status'), reason=reply.get('reason'),
                                                    structured=unit.get('structured'), unverified=missing[:20],
                                                    load_error=reply.get('load_error'), outcome_error=reply.get('outcome_error')))
            if row['findings']:
                shutil.copyfile(pyc, findings_dir / ('%06d-%s.pyc' % (case['id'], case['release'])))
            return row
        finally:
            slots.put(slot)

    rows = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for row in pool.map(run_case, cases):
            if row is not None:
                rows.append(row)
    for oracle in oracles.values():
        oracle.close()
    elapsed = time.monotonic() - started
    findings = collections.Counter()
    by_class = collections.defaultdict(collections.Counter)
    returns = collections.defaultdict(collections.Counter)
    peaks = collections.defaultdict(int)
    slowest = collections.defaultdict(float)
    structured = collections.Counter()
    for row in rows:
        for finding in row['findings']:
            findings[finding['kind']] += 1
            by_class[row['klass']][finding['kind']] += 1
        for name, item in row['tools'].items():
            returns[name][str(item['rc'])] += 1
            if item.get('peak'):
                peaks[name] = max(peaks[name], item['peak'])
            slowest[name] = max(slowest[name], item['seconds'])
            if item.get('structured'):
                structured[name] += 1
    summary = dict(label=args.label, cases_in_manifest=len(manifest['cases']), unique_cases=len(cases), cases_run=len(rows),
                   elapsed_seconds=round(elapsed, 1), timeout_seconds=args.timeout, memory_limit_mb=args.memory_mb,
                   report_mb=args.report_mb, tools=[t[0] for t in tools], oracles=sorted(oracles),
                   classes=dict(collections.Counter(r['klass'] for r in rows)),
                   releases=dict(collections.Counter(r['release'] for r in rows)),
                   returns={k: dict(v) for k, v in returns.items()}, peak_bytes=dict(peaks),
                   slowest_seconds={k: round(v, 3) for k, v in slowest.items()},
                   cases_with_structured_objects=dict(structured), findings=dict(findings),
                   findings_by_class={k: dict(v) for k, v in by_class.items()},
                   unchecked_structured=sum(1 for r in rows if r.get('unchecked')),
                   oracle_restarts=sum(o.restarts for o in oracles.values()),
                   executables={t: hashlib.sha256(Path(p).read_bytes()).hexdigest() for t, p in
                                (('source', args.source_driver), ('raw', args.raw_driver), ('console', args.console)) if p})
    (args.work / 'results.json').write_text(json.dumps(dict(summary=summary, rows=rows), indent=1) + '\n', encoding='utf-8')
    print(json.dumps(summary, indent=1))
    for row in rows:
        for finding in row['findings']:
            print('FINDING', row['id'], row['release'], row['klass'], row['detail'][:80], '|', finding['kind'],
                  finding.get('tool'), str(finding.get('rc_hex') or finding.get('status') or finding.get('text') or '')[:160])
    return 1 if rows and any(r['findings'] for r in rows) else 0


if __name__ == '__main__':
    sys.exit(main())

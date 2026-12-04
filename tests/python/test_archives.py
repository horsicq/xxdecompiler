# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Synthetic archive and directory gates. Input and emitted code are never executed."""
import argparse
import importlib.util
import io
import json
import marshal
import os
from pathlib import Path
import struct
import subprocess
import sys
import zipfile
import zlib

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compare_code as oracle

SOURCE = 'value = "archive literal"\ndef f(a=1):\n    return a + value\n'


def make_pyz(entries, magic=None):
    payload = bytearray(b'PYZ\0' + (magic or importlib.util.MAGIC_NUMBER) + bytes(4))
    toc = []
    for name, kind, plain in entries:
        if kind == 3:
            toc.append((name, (kind, len(payload), 0)))
        else:
            packed = zlib.compress(plain)
            toc.append((name, (kind, len(payload), len(packed))))
            payload.extend(packed)
    struct.pack_into('>I', payload, 8, len(payload))
    payload.extend(marshal.dumps(toc))
    return bytes(payload)


def make_carchive(entries, version=None, cookie_size=88):
    payload, toc = bytearray(), bytearray()
    for name, kind, plain, compressed in entries:
        packed = zlib.compress(plain) if compressed else plain
        encoded = name.encode('utf-8') + b'\0'
        length = (18 + len(encoded) + 15) & ~15
        toc.extend(struct.pack('>IIIIBc', length, len(payload), len(packed), len(plain), int(compressed), kind.encode()))
        toc.extend(encoded + bytes(length - 18 - len(encoded)))
        payload.extend(packed)
    cookie = b'MEI\x0c\x0b\x0a\x0b\x0e' + struct.pack('>IIII', len(payload) + len(toc) + cookie_size,
                len(payload), len(toc), version or sys.version_info.major * 100 + sys.version_info.minor)
    if cookie_size == 88:
        cookie += b'python.dll' + bytes(54)
    return b'own synthetic bootloader stub\n' + payload + toc + cookie


def make_zip(entries, compression=zipfile.ZIP_DEFLATED):
    b = io.BytesIO()
    with zipfile.ZipFile(b, 'w', compression=compression) as z:
        for name, data in entries:
            z.writestr(name, data)
    return b.getvalue()


def fixtures(work):
    code = compile(SOURCE, 'archive-fixture.py', 'exec', dont_inherit=True, optimize=0)
    raw = marshal.dumps(code)
    pyc = importlib.util.MAGIC_NUMBER + bytes(12) + raw
    pyz = make_pyz([('plain.mod', 0, raw), ('package', 1, raw), ('namespace', 3, b'')])
    values = {
        'unit.pyc': pyc,
        'bare.bin': raw,
        'modules.pyz': pyz,
        'modules.pkg': make_carchive([('entry', 's', raw, True), ('helper', 'm', raw, False),
                                     ('PYZ-00.pyz', 'z', pyz, True), ('ignored.txt', 'x', b'not code', False)]),
        'nested-zip.pkg': make_carchive([('lib.zip', 'Z', make_zip([('pkg/unit.pyc', pyc)]), True)]),
        'legacy.pkg': make_carchive([('entry', 's', raw, False)], cookie_size=24),
        'modules.zip': make_zip([('pkg/unit.pyc', pyc), ('data.txt', b'ignored')]),
        'stored.egg': make_zip([('unit.pyc', pyc)], zipfile.ZIP_STORED),
        'modules.whl': make_zip([('pkg/unit.pyc', pyc)]),
        'empty.zip': make_zip([('data.txt', b'ignored')]),
    }
    work.mkdir(parents=True, exist_ok=True)
    for name, data in values.items():
        (work / name).write_bytes(data)
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--driver', type=Path)
    parser.add_argument('--console', type=Path)
    parser.add_argument('--work', required=True, type=Path)
    args = parser.parse_args()
    args.work = args.work.resolve()
    if args.driver:
        args.driver = args.driver.resolve()
    if args.console:
        args.console = args.console.resolve()
    values = fixtures(args.work)
    checks = 0
    verified = 0
    skipped = []
    # J4 made the straight-line fixtures structured on 3.10-3.13 (J9 was written against the 3.12-only J3 tree).
    expected_rc = 0 if (3, 10) <= sys.version_info[:2] <= (3, 13) else 2

    def check(condition, message):
        nonlocal checks
        checks += 1
        if not condition:
            raise AssertionError(message)

    def run(command, expected=None):
        proc = subprocess.run([str(a) for a in command], capture_output=True, text=True, timeout=15,
                              creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        check(proc.returncode in (0, 1, 2), 'crash: ' + str(proc.returncode) + proc.stderr)
        if expected is not None:
            check(proc.returncode == expected, str(command) + '\n' + proc.stdout + proc.stderr)
        return proc

    def compare(path):
        nonlocal verified
        compile(path.read_bytes(), str(path), 'exec', dont_inherit=True)
        check(True, 'output parses')
        if expected_rc == 0:
            result = oracle.compare_paths(args.work / 'unit.pyc', path)
            check(result['status'] == 'verified', str(result))
            verified += 1

    detached_parent=compile('def function_root():\n    pass\n','<detached-root>','exec',dont_inherit=True)
    detached=next(v for v in detached_parent.co_consts if hasattr(v,'co_code'))
    detached_pyc=importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(detached)
    (args.work/'detached.zip').write_bytes(make_zip([('detached.pyc',detached_pyc)]))
    (args.work/'detached.bin').write_bytes(marshal.dumps(detached))

    if args.driver:
        run([args.driver, "--contract"], 0)
        for name, count in [('modules.pyz', 2), ('modules.pkg', 4), ('nested-zip.pkg', 1), ('modules.zip', 1),
                            ('stored.egg', 1), ('modules.whl', 1), ('empty.zip', 0)]:
            proc = run([args.driver, args.work/name, '--index'], 0)
            check(json.loads(proc.stdout)['count'] == count, name + ': inventory')
            for index in range(count):
                output = args.work / (name + '-' + str(index) + '.py')
                run([args.driver, args.work/name, output, 0, 0, 0, index], expected_rc)
                compare(output)
        output = args.work/'exact-limit.py'
        run([args.driver,args.work/'modules.zip',output,2,len(values['unit.pyc']),len(values['unit.pyc'])],expected_rc)
        compare(output)
        run([args.driver,args.work/'modules.zip',output,2,len(values['unit.pyc'])-1,0],1)
        refused=args.work/'detached-refused.py'
        if refused.exists():refused.unlink()
        run([args.driver,args.work/'detached.zip',refused],1)
        check(not refused.exists(),'detached code cannot be a complete module')
        for limits in [(1, 0, 0), (0, 1, 0), (0, 0, 1), (4097, 0, 0)]:
            run([args.driver, args.work/'modules.pkg', '--index', *limits], 1)
        output = args.work/'legacy.py'
        magic = int.from_bytes(importlib.util.MAGIC_NUMBER[:2], 'little')
        run([args.driver, args.work/'legacy.pkg', output], 1)
        run([args.driver, args.work/'legacy.pkg', output, 0, 0, 0, 0, magic], expected_rc)
        compare(output)
        run([args.driver, args.work/'modules.zip', output, 0, 0, 0, 999], 1)
        bad = bytearray(values['modules.pyz'])
        toc_offset = int.from_bytes(bad[8:12], 'big')
        first_stream = marshal.loads(bytes(bad[toc_offset:]))[0][1]
        bad[first_stream[1]+first_stream[2]-1] ^= 1  # Adler trailer, with valid header/payload
        (args.work/'checksum.pyz').write_bytes(bad)
        run([args.driver, args.work/'checksum.pyz', output], 1)
        bad_zip = bytearray(values['modules.zip'])
        central = bad_zip.index(b'PK\x01\x02')
        changed_crc = struct.unpack_from('<I', bad_zip, 14)[0] ^ 1
        struct.pack_into('<I', bad_zip, 14, changed_crc)
        struct.pack_into('<I', bad_zip, central+16, changed_crc)
        (args.work/'checksum.zip').write_bytes(bad_zip)
        run([args.driver, args.work/'checksum.zip', output], 1)
        bad_script = bytearray(values['modules.pkg'])
        packed_script = zlib.compress(values['bare.bin'])
        script_offset = bad_script.index(packed_script)
        bad_script[script_offset+len(packed_script)-1] ^= 1
        (args.work/'checksum.pkg').write_bytes(bad_script)
        run([args.driver, args.work/'checksum.pkg', output], 1)

        for name in ['modules.zip', 'modules.pyz', 'modules.pkg']:
            (args.work/'truncated.bin').write_bytes(values[name][:len(values[name])//2])
            run([args.driver, args.work/'truncated.bin', '--index'], 1)

    if args.console:
        # Re-running a gate reuses its work folder, without stale malformed inputs.
        previous_bad = args.work/'input-tree/bad.pyc'
        if previous_bad.exists():
            previous_bad.unlink()
        for name, count in [('modules.pyz', 2), ('modules.pkg', 4), ('nested-zip.pkg', 1), ('modules.zip', 1), ('stored.egg', 1), ('modules.whl', 1)]:
            output = args.work/(name + '-out')
            run([args.console, args.work/name, '--output', output], expected_rc)
            report = json.loads((output/'report.json').read_text())
            check(len(report['units']) == count, name + ': unit count')
            check((output/'report.txt').is_file(), 'text report')
            check(report['failed_units'] == 0, str(report))
            for unit in report['units']:
                target = output/unit['output']
                check(target.suffix == '.py', 'source extension')
                compare(target)
        run([args.console, args.work/'modules.zip', '--list'], 0)
        run([args.console, args.work/'modules.zip'], 1)
        directory = args.work/'input-tree'
        (directory/'a/b').mkdir(parents=True, exist_ok=True)
        (directory/'root.pyc').write_bytes(values['unit.pyc'])
        (directory/'a/b/child.pyc').write_bytes(values['unit.pyc'])
        (directory/'ignore.py').write_text('raise RuntimeError("must not run")\n')
        output = args.work/'tree-out'
        run([args.console, directory, '--output', output], expected_rc)
        check((output/'root.py').is_file() and (output/'a/b/child.py').is_file(), 'same directory tree')
        compare(output/'root.py')
        # Parse failures remain distinct from incomplete source.
        (directory/'bad.pyc').write_bytes(b'not bytecode')
        run([args.console, directory, '--output', args.work/'bad-tree-out'], 1)
        check(json.loads((args.work/'bad-tree-out/report.json').read_text())['failed_units'] == 1, 'failed member reporting')
        magic = int.from_bytes(importlib.util.MAGIC_NUMBER[:2], 'little')
        output = args.work/'bare.py'
        run([args.console, args.work/'bare.bin', '--family', 'python', '--magic', magic, '--output', output], expected_rc)
        compare(output)
        refused=args.work/'detached-console.py'
        if refused.exists():refused.unlink()
        run([args.console,args.work/'detached.bin','--family','python','--magic',magic,'--output',refused],1)
        check(not refused.exists(),'bare detached function refused for SOURCE')
        if hasattr(metadata_root := compile('pass\n','<root-qualname>','exec',dont_inherit=True),'co_qualname'):
            wrong_qualname=metadata_root.replace(co_qualname='wrong_module')
            (args.work/'wrong-qualname.bin').write_bytes(marshal.dumps(wrong_qualname))
            run([args.console,args.work/'wrong-qualname.bin','--family','python','--magic',magic,'--output',refused],1)
        run([args.console, args.work/'bare.bin', '--magic', magic], 1)
        run([args.console, args.work/'bare.bin', '--family', 'python', '--magic', 1], 1)
        output = args.work/'lines.py'
        run([args.console, args.work/'unit.pyc', '--lines', '--output', output], expected_rc)
        check(b'original first line' in output.read_bytes(), 'original line metadata')
        compare(output)
        long_code = compile('value = ' + repr('z'*4096) + '\n', '<long-literal>', 'exec', dont_inherit=True)
        (args.work/'long.pyc').write_bytes(importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(long_code))
        output = args.work/'shortened.py'
        proc = run([args.console, args.work/'long.pyc', '--max-literal', 32, '--output', output, '--report'], 2)
        report = json.loads(proc.stdout)
        check(not report['complete'] and report['fallback'] > 0, 'omission cannot be complete')
        check(b'z'*33 not in output.read_bytes() and b'literal omitted' in output.read_bytes(), 'marked placeholder')
        compile(output.read_bytes(), '<shortened>', 'exec', dont_inherit=True)
        integer_code=compile('value = 1099511627776\n','<integer-payload>','exec',dont_inherit=True)
        (args.work/'integer.pyc').write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(integer_code))
        integer_output=args.work/'integer-omitted.py'
        run([args.console,args.work/'integer.pyc','--max-literal',2,'--output',integer_output],2)
        check(b'1099511627776' not in integer_output.read_bytes() and b'literal omitted' in integer_output.read_bytes(),
              'integer payload omission also redacts disassembly')
        # Code bytes and metadata are not subject to the literal cap.
        output = args.work/'bounded.py'
        run([args.console, args.work/'unit.pyc', '--max-literal', 128, '--output', output], expected_rc)
        compare(output)
        # Long code/name tables with only a tiny integer literal stay unredacted.
        metadata_code = compile(''.join('metadata_%d = 1\n' % i for i in range(300)),
                                '<metadata-is-not-a-literal>', 'exec', dont_inherit=True)
        metadata_pyc = args.work/'metadata.pyc'
        metadata_pyc.write_bytes(importlib.util.MAGIC_NUMBER+bytes(12)+marshal.dumps(metadata_code))
        metadata_output = args.work/'metadata.py'
        run([args.console,metadata_pyc,'--max-literal',1,'--output',metadata_output],expected_rc)
        check(b'<literal omitted' not in metadata_output.read_bytes(),'metadata excluded from literal omission')
        if expected_rc == 0:
            comparison=oracle.compare_paths(metadata_pyc,metadata_output)
            check(comparison['status']=='verified',str(comparison))
            verified += 1
        evil = make_zip([('../escape.pyc',values['unit.pyc']), ('safe.pyc',values['unit.pyc']), ('SAFE.pyc',values['unit.pyc'])])
        (args.work/'evil.zip').write_bytes(evil)
        output = args.work/'evil-out'
        run([args.console,args.work/'evil.zip','--output',output],1)
        report=json.loads((output/'report.json').read_text())
        check(report['failed_units']==2, 'traversal and collision rejected')
        check(not (args.work/'escape.py').exists(), 'no path escape')
        check(len(list(output.rglob('*.py')))==1, 'no output overwrite')
        unicode_name='\u00fcmlaut/unit.pyc'
        (args.work/'unicode.zip').write_bytes(make_zip([(unicode_name,values['unit.pyc'])]))
        unicode_out=args.work/'unicode-out'
        run([args.console,args.work/'unicode.zip','--output',unicode_out],expected_rc)
        unicode_report=json.loads((unicode_out/'report.json').read_text())
        check(unicode_report['units'][0]['input']==unicode_name,'Unicode member identity in JSON')
        check((unicode_out/'%c3%bcmlaut/unit.py').is_file(),'encoded Unicode output tree')
        # Existing hard links must not redirect source or report writes.
        sentinel = args.work/'hardlink-sentinel.txt'
        sentinel.write_bytes(b'unchanged sentinel')
        hard_out = args.work/'hardlink-out'
        hard_out.mkdir(exist_ok=True)
        for member in ('unit.py','report.json','report.txt'):
            target = hard_out/member
            if target.exists(): target.unlink()
            os.link(sentinel,target)
        run([args.console,args.work/'stored.egg','--output',hard_out],expected_rc)
        check(sentinel.read_bytes()==b'unchanged sentinel','hard link write isolation')
        check(json.loads((hard_out/'report.json').read_text())['failed_units']==0,'hard link reports replaced')
        linked_out=args.work/'symlink-out'
        linked_out.mkdir(exist_ok=True)
        target=args.work/'symlink-target'
        target.mkdir(exist_ok=True)
        link=linked_out/'pkg'
        try:
            if not link.exists(): os.symlink(target,link,target_is_directory=True)
        except OSError as exc:
            skipped.append('symlink creation unavailable: '+str(exc))
        else:
            run([args.console,args.work/'modules.zip','--output',linked_out],1)
            check(not (target/'unit.py').exists(),'output directory link refused')
        for option in ('--max-literal','--magic'):
            run([args.console,args.work/'unit.pyc',option,'-1'],1)
        run([args.console,args.work/'unit.pyc','--max-literal','0'],1)
    result = {'release': sys.version, 'magic': importlib.util.MAGIC_NUMBER.hex(), 'checks': checks, 'verified_outputs': verified, 'skipped': skipped}
    (args.work/'test-result.json').write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

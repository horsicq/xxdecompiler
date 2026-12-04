"""Compile real CPython input and compare generated source behavior.

The C implementation itself never imports Python or executes input bytecode.
Usage: python python_roundtrip.py TEST_EXECUTABLE OUTPUT_DIRECTORY
"""
import pathlib
import py_compile
import struct
import subprocess
import sys

SOURCE = r'''
def add(a,b): return a+b
def branch(a):
    if a < 0: return -a
    return a+7
def total(n):
    s=0
    while n > 0:
        s += n
        n -= 1
    return s
def for_total(xs):
    s=0
    for x in xs: s += x
    return s
def call_abs(a): return abs(a)
def mutate(xs):
    xs += [3]
    return xs
def first(xs): return xs[0]
def get_attr(o): return o.real
def unicode_value(): return "A\x00\u00e9\U0001f600\ud800"
def float_value(): return -0.0
def method_call(xs):
    xs.append(7)
    return len(xs)
def shortcircuit(a,b): return a or b
def compare(a,b): return a < b
def boolconv(a):
    if a: return 1
    return 0
def unsafe(a):
    try: return 1//a
    except ZeroDivisionError: return 0
'''

def main():
    executable, directory = sys.argv[1:]
    output = pathlib.Path(directory)
    output.mkdir(parents=True, exist_ok=True)
    original = output / "fixture.py"
    pyc = output / "fixture.pyc"
    generated = output / "generated.py"
    original.write_text(SOURCE, encoding="utf-8")
    py_compile.compile(str(original), cfile=str(pyc), doraise=True)
    subprocess.run([executable, str(pyc), str(generated)], check=True)
    # Release3.14 code-object layout and opcodes, independent of host Python.
    def marshalled_bytes(value): return b's' + struct.pack('<I', len(value)) + value
    def marshalled_text(value):
        encoded = value.encode('utf-8')
        return b'u' + struct.pack('<I', len(encoded)) + encoded
    newest = (b'\x2b\x0e\r\n' + bytes(12) + b'c' + struct.pack('<IIIII', 0, 0, 0, 2, 3)
              + marshalled_bytes(bytes.fromhex('5e075e082c00000000000000000000002300'))
              + b')\x01N' + b')\x00' + b')\x00' + marshalled_bytes(b'')
              + marshalled_text('raw314.py') + marshalled_text('latest_file') + marshalled_text('latest_file')
              + struct.pack('<I', 1) + marshalled_bytes(b'') + marshalled_bytes(b''))
    newest_path = output / 'latest314.pyc'
    newest_path.write_bytes(newest)
    subprocess.run([executable, '--latest', str(newest_path)], check=True)
    reference, rebuilt = {}, {}
    exec(compile(SOURCE, str(original), "exec"), reference)
    exec(compile(generated.read_text(encoding="utf-8"), str(generated), "exec"), rebuilt)
    assert rebuilt["raw_latest"]() == 15
    for name, arguments in [
        ("add", (7, -3)), ("add", (2**80, 2**90)),
        ("branch", (-11,)), ("branch", (8,)), ("total", (0,)), ("total", (20,)),
        ("for_total", ([],)), ("for_total", ([2, 3, -8],)), ("call_abs", (-19,)),
        ("first", ([14, 3],)), ("get_attr", (3+4j,)), ("unicode_value", ()),
        ("shortcircuit", (0, 9)), ("shortcircuit", ([1], [2])),
        ("compare", (3, 9)), ("compare", (9, 3)), ("boolconv", ([],)), ("boolconv", ([2],)),
    ]:
        expected = reference[name](*arguments)
        actual = rebuilt[name](*arguments)
        assert actual == expected, (name, arguments, expected, actual)
    for name in ("mutate", "method_call"):
        left, right = [1, 2], [1, 2]
        assert reference[name](left) == rebuilt[name](right)
        assert left == right
    assert struct.pack("d", reference["float_value"]()) == struct.pack("d", rebuilt["float_value"]())
    for name, arguments, exception in [("first", ([],), IndexError), ("get_attr", (None,), AttributeError)]:
        for namespace in (reference, rebuilt):
            try: namespace[name](*arguments)
            except exception: pass
            else: raise AssertionError((name, "did not raise", exception))
    # Malformed/truncated marshal records must fail without producing source.
    data = pyc.read_bytes()
    for i, damaged in enumerate((data[:16], data[:-1], data[:16] + b"r\xff\xff\xff\xff", data + b"junk")):
        broken = output / ("broken%d.pyc" % i)
        broken.write_bytes(damaged)
        completed = subprocess.run([executable, str(broken), str(output / ("broken%d.py" % i))], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        assert completed.returncode != 0
    print("Python %s source roundtrip passed" % sys.version.split()[0])

if __name__ == "__main__": main()

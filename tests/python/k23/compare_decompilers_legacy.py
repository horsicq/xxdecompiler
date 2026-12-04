# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""CPython API/header portability only; the project Comparator is unchanged.

This file is Python 2.7 syntax. The generated private portable oracle is a copy
of our own compare_code.py with documented API substitutions (not tool code).
"""
import binascii
import dis
import io
import marshal
import struct
import sys
import types

MAX_BYTES = 64 * 1024 * 1024
MAX_NODES = 1000000


def load_pyc(path):
    import imp
    with open(str(path), 'rb') as stream:
        data = stream.read(MAX_BYTES + 1)
    header = 8 if sys.version_info[0] == 2 else 12 if sys.version_info[:2] < (3, 7) else 16
    if not header < len(data) <= MAX_BYTES or data[:4] != imp.get_magic():
        raise ValueError('pyc size or matching interpreter magic invalid')
    if header == 16 and struct.unpack('<I', data[4:8])[0] not in (0, 1, 3):
        raise ValueError('invalid pyc header flags')
    # 2.7's marshal.load requires a real file, not BytesIO.
    with open(str(path), 'rb') as stream:
        stream.seek(header)
        code = marshal.load(stream)
        if type(code) is not types.CodeType or stream.read(1):
            raise ValueError('expected one module code object and no trailing data')
    return code


def canonical27(code):
    """Numeric CPython 2.7 instructions; relative/absolute jumps become indexes.

    2.7 uses one-byte opcodes, two-byte little-endian arguments and 16-bit
    EXTENDED_ARG accumulation. It does not have wordcode or exception tables.
    SETUP_* instructions, block operations and numeric operands stay exact.
    """
    data = bytearray(code.co_code)
    if len(data) > 2 * MAX_NODES:
        raise ValueError('instruction size/work limit')
    rows, aliases, prefixes = [], {}, []
    offset, extended = 0, 0
    while offset < len(data):
        start = offset
        op = data[offset]
        offset += 1
        arg = None
        if op >= dis.HAVE_ARGUMENT:
            if offset + 2 > len(data):
                raise ValueError('truncated instruction')
            arg = data[offset] + (data[offset + 1] << 8) + extended
            offset += 2
        if op == dis.EXTENDED_ARG:
            prefixes.append(start)
            extended = arg << 16
            continue
        extended = 0
        if dis.opname[op].startswith('<'):
            raise ValueError('unknown opcode')
        for alias in prefixes + [start]:
            aliases[alias] = len(rows)
        prefixes = []
        rows.append((op, arg, offset))
        if len(rows) > MAX_NODES:
            raise ValueError('instruction work limit')
    if prefixes:
        raise ValueError('trailing EXTENDED_ARG')
    aliases[len(data)] = len(rows)
    result = []
    for op, arg, end in rows:
        if op in dis.hasjabs or op in dis.hasjrel:
            target = arg + end if op in dis.hasjrel else arg
            if target not in aliases:
                raise ValueError('jump outside instruction boundaries')
            arg = aliases[target]
        result.append((dis.opname[op], arg))
    return result, []


def integer_hex(value):
    # Same magnitude bytes as int.to_bytes, including the empty encoding of 0.
    digits = ('%x' % abs(value)).rstrip('L') if value else ''
    return ('0' + digits) if len(digits) % 2 else digits


def install(oracle):
    if sys.version_info[:2] < (3, 7):
        oracle.load_pyc = load_pyc
    if sys.version_info[0] == 2:
        oracle.canonical = canonical27
        oracle.integer_hex = integer_hex


def load_oracle(path):
    if sys.version_info[:2] >= (3, 6):
        import importlib.util
        spec = importlib.util.spec_from_file_location('project_compile_only_oracle', str(path))
        oracle = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(oracle)
    else:
        import imp
        import os
        portable = os.path.join(os.path.dirname(__file__), 'compare_decompilers_portable_oracle.py')
        oracle = imp.load_source('project_compile_only_oracle', portable)
    install(oracle)
    return oracle

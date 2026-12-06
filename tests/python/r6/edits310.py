# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""3.10 jump-unit relocation and PEP 626 line-table encoding for R6 edits."""
import dis
import opcode

def assemble(rows):
    args = [row[1] for row in rows]
    for _ in range(16):
        offsets, at = [], 0
        for arg in args:
            prefix = 0
            while arg >> (8 * (prefix + 1)):
                prefix += 1
            offsets.append(at)
            at += 2 * prefix + 2
        offsets.append(at)
        fresh = []
        for index, (name, arg, target) in enumerate(rows):
            if target is None:
                fresh.append(arg)
            elif opcode.opmap[name] in dis.hasjrel:
                fresh.append((offsets[target] - offsets[index + 1]) // 2)
            else:
                fresh.append(offsets[target] // 2)
        if fresh == args:
            break
        args = fresh
    else:
        raise AssertionError('jump relocation did not converge')
    out = bytearray()
    for (name, _, _), arg in zip(rows, args):
        assert arg >= 0, (name, arg)
        for shift in (24, 16, 8):
            if arg >> shift:
                out += bytes((opcode.EXTENDED_ARG, (arg >> shift) & 255))
        out += bytes((opcode.opmap[name], arg & 255))
    return bytes(out)



def offsets(rows):
    out, at = [], 0
    for _, arg, _ in rows:
        out.append(at)
        at += 2 + 2 * sum(1 for shift in (8, 16, 24) if arg >> shift)
    return out


def relined(code, old_rows, new_rows, index_map, extra=None):
    old_off, new_off = offsets(old_rows), offsets(new_rows)
    ranges = list(code.co_lines())
    lines = [None] * len(new_rows)
    mapped = set()
    for i, offset in enumerate(old_off):
        j = index_map(i)
        if j is None or j >= len(new_rows):
            continue
        line = next((line for lo, hi, line in ranges if lo <= offset < hi), None)
        lines[j] = line
        mapped.add(j)
    for j in range(len(lines)):
        if j not in mapped:
            lines[j] = lines[j - 1] if j else code.co_firstlineno
    if extra is not None:
        lines[extra] = max((x for x in lines if x is not None), default=code.co_firstlineno) + 1
    end = len(assemble(new_rows))
    segments = []
    for j, line in enumerate(lines):
        length = (new_off[j + 1] if j + 1 < len(lines) else end) - new_off[j]
        if segments and segments[-1][1] == line:
            segments[-1][0] += length
        else:
            segments.append([length, line])
    out, current = bytearray(), code.co_firstlineno
    for length, line in segments:
        delta = 0 if line is None else line - current
        while delta > 127:
            out += bytes((0, 127)); delta -= 127
        while delta < -127:
            out += bytes((0, 129)); delta += 127
        while length:
            step = min(length, 254)
            out += bytes((step, 128 if line is None else delta & 255))
            length -= step; delta = 0
        if line is not None:
            current = line
    return bytes(out)


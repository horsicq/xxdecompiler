# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""R8: jump widths near the one-byte boundary (3.6-3.9), compile-only fixture.

An `else` behind a `return` in front of the loop gives the assembler two more
bytes that the peephole pass deletes afterwards; whether a jump in the loop
gets an EXTENDED_ARG, and with it whether it is threaded, depends on them.
Nothing here is imported or executed.
"""


def plain_30(self, i, decode, a, b, c, d, rows):
    if self.m():
        if decode:
            return None
        if i is None:
            return self.p
        else:
            return self.p[i]
    a = b.x0(c)
    a = b.x1(c)
    a = b.x2(c)
    a = b.x3(c)
    a = b.x4(c)
    a = b.x5(c)
    a = b.x6(c)
    a = b.x7(c)
    a = b.x8(c)
    a = b.x9(c)
    for row in rows:
        if skip(row):
            continue
        if b:
            c = a.encode('ascii', 'se')
            if not decode:
                d = c.decode(self.g('charset', 'ascii'), 'replace')
        elif decode:
            c = a
    return d


def plain_43(self, i, decode, a, b, c, d, rows):
    if self.m():
        if decode:
            return None
        if i is None:
            return self.p
        else:
            return self.p[i]
    a = b.x0(c)
    a = b.x1(c)
    a = b.x2(c)
    a = b.x3(c)
    a = b.x4(c)
    a = b.x5(c)
    a = b.x6(c)
    a = b.x7(c)
    a = b.x8(c)
    a = b.x9(c)
    a = b.x10(c)
    a = b.x11(c)
    a = b.x12(c)
    a = b.x13(c)
    a = b
    for row in rows:
        if skip(row):
            continue
        if b:
            c = a.encode('ascii', 'se')
            if not decode:
                d = c.decode(self.g('charset', 'ascii'), 'replace')
        elif decode:
            c = a
    return d


def plain_44(self, i, decode, a, b, c, d, rows):
    if self.m():
        if decode:
            return None
        if i is None:
            return self.p
        else:
            return self.p[i]
    a = b.x0(c)
    a = b.x1(c)
    a = b.x2(c)
    a = b.x3(c)
    a = b.x4(c)
    a = b.x5(c)
    a = b.x6(c)
    a = b.x7(c)
    a = b.x8(c)
    a = b.x9(c)
    a = b.x10(c)
    a = b.x11(c)
    a = b.x12(c)
    a = b.x13(c)
    a = b
    a = b
    for row in rows:
        if skip(row):
            continue
        if b:
            c = a.encode('ascii', 'se')
            if not decode:
                d = c.decode(self.g('charset', 'ascii'), 'replace')
        elif decode:
            c = a
    return d


def plain_45(self, i, decode, a, b, c, d, rows):
    if self.m():
        if decode:
            return None
        if i is None:
            return self.p
        else:
            return self.p[i]
    a = b.x0(c)
    a = b.x1(c)
    a = b.x2(c)
    a = b.x3(c)
    a = b.x4(c)
    a = b.x5(c)
    a = b.x6(c)
    a = b.x7(c)
    a = b.x8(c)
    a = b.x9(c)
    a = b.x10(c)
    a = b.x11(c)
    a = b.x12(c)
    a = b.x13(c)
    a = b.x14(c)
    for row in rows:
        if skip(row):
            continue
        if b:
            c = a.encode('ascii', 'se')
            if not decode:
                d = c.decode(self.g('charset', 'ascii'), 'replace')
        elif decode:
            c = a
    return d


def plain_46(self, i, decode, a, b, c, d, rows):
    if self.m():
        if decode:
            return None
        if i is None:
            return self.p
        else:
            return self.p[i]
    a = b.x0(c)
    a = b.x1(c)
    a = b.x2(c)
    a = b.x3(c)
    a = b.x4(c)
    a = b.x5(c)
    a = b.x6(c)
    a = b.x7(c)
    a = b.x8(c)
    a = b.x9(c)
    a = b.x10(c)
    a = b.x11(c)
    a = b.x12(c)
    a = b.x13(c)
    a = b.x14(c)
    a = b
    for row in rows:
        if skip(row):
            continue
        if b:
            c = a.encode('ascii', 'se')
            if not decode:
                d = c.decode(self.g('charset', 'ascii'), 'replace')
        elif decode:
            c = a
    return d


def plain_60(self, i, decode, a, b, c, d, rows):
    if self.m():
        if decode:
            return None
        if i is None:
            return self.p
        else:
            return self.p[i]
    a = b.x0(c)
    a = b.x1(c)
    a = b.x2(c)
    a = b.x3(c)
    a = b.x4(c)
    a = b.x5(c)
    a = b.x6(c)
    a = b.x7(c)
    a = b.x8(c)
    a = b.x9(c)
    a = b.x10(c)
    a = b.x11(c)
    a = b.x12(c)
    a = b.x13(c)
    a = b.x14(c)
    a = b.x15(c)
    a = b.x16(c)
    a = b.x17(c)
    a = b.x18(c)
    a = b.x19(c)
    for row in rows:
        if skip(row):
            continue
        if b:
            c = a.encode('ascii', 'se')
            if not decode:
                d = c.decode(self.g('charset', 'ascii'), 'replace')
        elif decode:
            c = a
    return d

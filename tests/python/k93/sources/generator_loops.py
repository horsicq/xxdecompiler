# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K93: generators with try/except inside loops.
def keys(self):
    with G(self):
        for wr in self.data:
            obj = wr()
            if obj is not None:
                yield obj

def gen2(xs):
    for x in xs:
        try:
            g(x)
        except E:
            pass
        if x:
            yield x

def mdiff(line_pair_iterator, context):
    lines_to_write = 0
    while True:
        index = 0
        found_diff = False
        while(found_diff is False):
            try:
                from_line, to_line, found_diff = next(line_pair_iterator)
            except StopIteration:
                return
            index += 1
        lines_to_write = context-1
        try:
            while(lines_to_write):
                from_line, to_line, found_diff = next(line_pair_iterator)
                if found_diff:
                    lines_to_write = context-1
                else:
                    lines_to_write -= 1
                yield from_line, to_line, found_diff
        except StopIteration:
            return

def m3(it, n):
    yield 1
    while True:
        f()
        try:
            while n:
                n = g(it)
        except StopIteration:
            return

def m5(it, n):
    while True:
        f()
        try:
            while n:
                n = g(it)
                yield n
        except StopIteration:
            return

def m6(it, xs):
    yield 1
    for x in xs:
        f()
        try:
            g(x)
        except StopIteration:
            return

def m7(it, n):
    yield 1
    while n:
        f()
        try:
            n = g(n)
        except StopIteration:
            return

def gen_finally(xs):
    for x in xs:
        try:
            g(x)
        finally:
            h(x)
        yield x

def gen_with(xs):
    for x in xs:
        with G(x):
            g(x)
        yield x

def gen_except_only(xs):
    try:
        yield g(xs)
    except E:
        yield None

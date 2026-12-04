# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def suspended(xs):
    for x in xs:
        y = yield x
        yield y
    return

def empty_value():
    yield
    yield None

def early(a):
    if a:
        return
    yield a

def closed(a):
    def gen():
        yield a
    return gen

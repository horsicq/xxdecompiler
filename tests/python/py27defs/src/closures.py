# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer(a, *args, **kw):
    x = 1
    def inner(b=2):
        return a + x + b
    return inner

def relay(a):
    def middle(b):
        def inner(c=3):
            return a + b + c
        return inner
    return middle

def reassigned(a):
    a = 2
    return lambda x=1: a + x

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def unpacked(a, (b, (c, d)), x=2, *args, **kw):
    return a + b + c + d

def many((a,), (b,c)=(1,2)):
    return a+b+c

pair = lambda (a,b), c=1: a+b+c

def captured((a,b)):
    return lambda: a+b

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
from __future__ import division, unicode_literals, print_function

def closed(a):
    def inner(b=2):
        print(a / b)
        yield "value"
    return inner

@space.decorator(1)
def named(a=2):
    return lambda b=1: a/b

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def identity(a, b):
    if not (a is b):
        raise Error('distinct')
    return a

def not_identity(a, b):
    if not (a is not b):
        raise Error('same')
    return a

def member(a, b):
    if not (a in b):
        raise Error('missing')
    return a

def not_member(a, b):
    if not (a not in b):
        raise Error('present')
    return a

def member_loop(items, allowed):
    for item in items:
        if not (item in allowed):
            raise Error(item)
        consume(item)

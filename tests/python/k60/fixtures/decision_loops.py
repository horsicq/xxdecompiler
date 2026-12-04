# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def mixed(a, b, c):
    while a and (b or c):
        a = step(a)
    return a

def disjunction(a, b, c):
    while (a and b) or c:
        c = step(c)
    return c

def continued(a, b, c):
    while a and (b or c):
        if skip(a):
            a = step(a)
            continue
        consume(a)
        a = step(a)
    return a

def broken(a, b, c):
    while a and (b or c):
        if done(a):
            break
        a = step(a)
    else:
        consume(c)
    return a

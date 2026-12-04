# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def two(a, b):
    while a and b:
        a = step(a)
    return a


def three(a, b, c):
    while ready(a) and b and ready(c):
        a = step(a)
        if done(a):
            break
    else:
        use(c)
    return a


def nested(items, a, b):
    for item in items:
        while a and ready(b):
            use(item)
            a = step(a)
    return a

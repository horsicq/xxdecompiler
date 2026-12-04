# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def simple(a, b, c):
    if a < b < c:
        use(b)
    return c


def alternatives(a, b, c, d):
    if a <= b < c != d:
        use(a)
    else:
        use(d)
    return b


def calls():
    if first() < middle() < last():
        use()
    return finish()


def loop(values, a, b, c):
    for item in values:
        if a < item < c:
            use(item)
        use(b)
    return c


def tested(a, b, c):
    while a < b < c:
        a = step(a)
    return a


def closure(a, b, c):
    if a < b < c:
        def inner():
            return b
        use(inner)
    return a

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def after_return(stop, consume, a, b, c):
    if stop:
        return 17
    result = a if c else b
    return consume(result)


def after_raise(stop, consume, a, b, c):
    if stop:
        raise ValueError('stopped')
    result = a if c else b
    return consume(result)


def after_nested_exit(stop, other, consume, a, b, c):
    if stop:
        if other:
            return 29
        raise ValueError('other')
    consume(a if c else b)
    return a


def after_none(stop, consume, a, b, c):
    if stop:
        return
    result = a if c else b
    consume(result)

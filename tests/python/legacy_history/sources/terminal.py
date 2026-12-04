# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def fail(message):
    raise RuntimeError(message)


def select(flag, left, right):
    if flag:
        return left
    else:
        return right


def finish(flag, value):
    if flag:
        return value
    else:
        raise LookupError(value)


def refuse(flag, left, right):
    if flag:
        raise ValueError(left)
    else:
        raise TypeError(right)


def guarded_raises(flag, first, second):
    if flag:
        raise first
    raise second

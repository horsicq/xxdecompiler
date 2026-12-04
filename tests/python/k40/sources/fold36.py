# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Scalar constant expressions that the 3.6 peephole pass folds after code generation."""


def last(items):
    return items[-1]


def first_then_last(items):
    head = items[1]
    return head, items[-1]


def guarded(items):
    if items:
        return items[-1]
    return 0


def seconds(days):
    return days * (24 * 3600) + 60 * 60


def repeated(items):
    return items[-1], items[-1], -2


def limits(value):
    return (2 ** 31 - 1, -2 ** 31, value)


def texts(flag):
    if flag:
        return 'left' + 'right'
    return '-' * 8, b'=' * 4


def mixed(value):
    pair = (-1, 2)
    wide = (1, -2.5, 'a' * 3, None)
    return pair, wide, value


def bits(value):
    return value & ~7, value | 1 << 10, value ^ 0xff00 >> 4


def default_minus(value, step=-1, scale=1.5 * 4):
    return value[::step], scale


def shared(value):
    a = value + 3600
    b = value - 60 * 60
    c = -3600
    return a, b, c


def tail_not(owner, when):
    if (when == 'MIDNIGHT' or when.startswith('W')) and not owner.utc:
        when = -1
    return when

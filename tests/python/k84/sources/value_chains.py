# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K84 fixture: Boolean value chains and negated leaves. Compiled and compared, never executed."""


def lookup(table, key, line):
    key = table.normalize(key)
    return key in table.marks and         line in table.marks[key] and         Registry.items[key, line] or []


def pick(first, second, other):
    return first and second or other


def pick_more(first, second, third, other):
    return first and second and third or other


def named(label):
    return label.isupper() and (label.startswith('KEY') and not label.startswith('KEY_')) or label.startswith('ALT_')


def mixed(first, second, third, fourth, other):
    return first and second and not third or fourth


def grouped(first, second, third, fourth):
    return (first or second or not third) and fourth


def guarded(first, second):
    if first or not second:
        return 1
    return 0


def leading(first, second):
    if not first and second:
        act()
    after()


def both(first, second):
    if not first and not second:
        act()
    else:
        other()
    after()


def choose(first, second, third, value=3):
    if first and second or third:
        value = 1
    else:
        value = 2
    return value

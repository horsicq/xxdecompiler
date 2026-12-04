# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def negated_pair(a, b, c):
    if not a < b < c:
        record(b)
    return a


def negated_long(a, b, c, d):
    if not first(a) <= middle(b) < middle(c) != last(d):
        record(a)
    return d


def negated_identity(a, b, c):
    if not a is b is c:
        record(c)
    return a


def negated_membership(a, b, c):
    if not a in b in c:
        record(a)
    return b

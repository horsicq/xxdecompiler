# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K95 fixture: a chained-comparison if that ends its enclosing suite."""


def nested(c, enabled):
    if enabled:
        if 0 <= c <= 5:
            notify(c)
    finish(c)


def conjunction(c, enabled):
    if enabled and 0 <= c <= 5:
        notify(c)
    finish(c)


def three_terms(c, enabled):
    if enabled and 0 <= c <= 5 and c != 3:
        notify(c)
    finish(c)


def in_loop(items, enabled):
    for c in items:
        if enabled:
            if 0 <= c <= 5:
                notify(c)
    finish(items)


def in_while(c, node):
    while node:
        if 0 <= c <= 5:
            notify(c)
        node = node.next


def elif_arm(c, enabled):
    if enabled:
        count = 1
        if 0 <= c <= 5:
            notify(c)
    elif c:
        finish(c)
    return 3


def near_disjunction(c, enabled):
    """Near miss: a chain after "or" keeps its fallback."""
    if enabled or 0 <= c <= 5:
        notify(c)
    finish(c)


def near_return(c, enabled):
    """Near miss: the nested suite returns."""
    if enabled:
        if 0 <= c <= 5:
            return 1
    return 2

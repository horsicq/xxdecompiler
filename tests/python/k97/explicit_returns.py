# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K97 fixture: an explicit return None after a try whose handler returns (3.12 keeps a line-marker NOP before it)."""


def explicit_none(items, effect, other):
    try:
        for item in items:
            if item:
                return item
            effect(item)
    except ValueError:
        other(1)
        return 9
    return None


def bare_return(items, effect, other):
    try:
        for item in items:
            if item:
                return item
            effect(item)
    except ValueError:
        other(1)
        return 9
    return


def no_loop(a, other):
    try:
        if a:
            return a
        other(2)
    except ValueError:
        other(1)
        return 9
    return None


def loop_no_return(items, effect, other):
    try:
        for item in items:
            effect(item)
    except ValueError:
        other(1)
        return 9
    return None

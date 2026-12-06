# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def guarded_loop(test, effect):
    try:
        while test():
            effect()
    except ValueError:
        return 7
    return 3


def guarded_conjunction(test, ready, effect):
    try:
        while test() and ready():
            effect()
    except ValueError:
        return 7
    return 3


def guarded_continue(test, ready, effect):
    try:
        while test():
            if ready():
                continue
            effect()
    except ValueError:
        return 7
    return 3


def guarded_comparison(value, limit, effect):
    try:
        while value < limit:
            value = effect(value)
    except ValueError:
        return 7
    return 3


def guarded_none(value, effect):
    try:
        while value is not None:
            value = effect(value)
    except ValueError:
        return 7
    return 3


def guarded_source_pass(test, effect):
    try:
        while test():
            effect()
    except ValueError:
        return 7
    pass
    return 3


def guarded_disjunction(test, ready, effect):
    try:
        while test() or ready():
            effect()
    except ValueError:
        return 7
    return 3


def guarded_negative(test, effect):
    try:
        while not test():
            effect()
    except ValueError:
        return 7
    return 3


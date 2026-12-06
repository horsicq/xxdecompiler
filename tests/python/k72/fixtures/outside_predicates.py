# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def before_loop(a, b, test, effect):
    if a < b:
        effect()
    try:
        while test():
            effect()
    except ValueError:
        return 7
    return 3


def after_loop(a, b, test, effect):
    try:
        while test():
            effect()
    except ValueError:
        return 7
    if a <= b:
        effect()
    return 3


def before_truth(marker, test, effect):
    if marker:
        effect()
    try:
        while test():
            effect()
    except ValueError:
        return 7
    return 3


def value_tests(a, b, test, effect):
    values = (a < b, a <= b, a == b, a != b, a > b, a >= b)
    try:
        while test():
            effect()
    except ValueError:
        return 7
    return values


def direct_test(test, effect):
    try:
        while test:
            effect()
    except ValueError:
        return 7
    return 3

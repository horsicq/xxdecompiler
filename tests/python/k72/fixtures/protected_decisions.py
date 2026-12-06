# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def protected_identity(a, b, ready, effect):
    try:
        if a is b or ready():
            effect()
    except ValueError:
        return 7
    return 3


def protected_membership(a, b, ready, effect):
    try:
        if a not in b or ready():
            effect()
    except ValueError:
        return 7
    return 3


def protected_mixed(first, second, third, effect):
    try:
        if (first() or second()) and third():
            effect()
    except ValueError:
        return 7
    return 3


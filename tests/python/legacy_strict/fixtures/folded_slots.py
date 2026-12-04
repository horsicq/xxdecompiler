# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def positional(target, keywords):
    return target(23, **keywords)


def display(items, last):
    return [23, *items, last]


def configured(value=True):
    return value


def folded_history(target, keywords):
    return target(14 + 9, **keywords)


def explicit_literal(target, keywords):
    return target(*(23,), **keywords)

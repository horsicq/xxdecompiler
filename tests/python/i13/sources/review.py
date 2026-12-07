# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# I13: fixtures for the review of R9's spelling refusals (compile only, never run).


def fstring_first(value):
    f'leading'
    return value


def fstring_late(value):
    work(value)
    f'hello'
    return 1


def fstring_braces(value):
    work(value)
    f'{{x}}'
    return value


def folded_string(value):
    work(value)
    'kept' if None else 'other'
    return 1


def positional_helper(target, keywords):
    def helper():
        pass
    return target(23, **keywords)


def positional_defaults(target, keywords):
    def helper(item=23):
        return item
    return target(helper, **keywords)


def masked_sequence(manager, values, others):
    for other in others:
        if other:
            continue
        step(other)
    for value in values:
        with manager:
            step(value)
        continue


def plain_sequence(values):
    for value in values:
        if value:
            continue
        step(value)

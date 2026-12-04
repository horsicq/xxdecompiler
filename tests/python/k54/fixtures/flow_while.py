# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def disjunction(first, second):
    while first or second:
        first = step(first)
        second = step(second)
    return first


def negative(value):
    while not ready(value):
        value = step(value)
    return value


def none_member(first, second, third):
    while first is None or second not in third:
        first = step(first)
    return second


def exits(first, second):
    while first or second:
        if stop(first):
            break
        first = step(first)
        if repeat(first):
            continue
        second = step(second)
    else:
        second = finish(second)
    return second

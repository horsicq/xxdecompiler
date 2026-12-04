# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def identity(left, right, flag):
    if left is right or flag:
        return apply(left)
    return other(right)


def member(value, collection, flag):
    if value not in collection or flag:
        return apply(value)
    return other(collection)


def assertion(first, second, third):
    assert first and (second or third)
    return first


def negated(first, second):
    if not first and second:
        apply(second)
    return first

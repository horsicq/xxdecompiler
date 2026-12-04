# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def call_value(flag, left, right):
    return apply(left if flag else right)


def tuple_value(flag, left, right):
    return (head(), left if flag else right)


def compare_chain(first, second, third, fourth):
    if first < second < third < fourth:
        return apply(first)
    return other(fourth)


def four_operations(flag, left, right):
    return outer(middle(inner(left if flag else right)))


def five_operations(flag, left, right):
    return outer(middle(inner(another(left if flag else right))))

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT


def empty_first(flag, value):
    if flag:
        pass
    else:
        value = change(value)
    return value


def empty_elif(first, second, value):
    if first:
        pass
    elif second:
        value = second_value(value)
    else:
        value = third_value(value)
    return value


def empty_then_loop(flag, items):
    if flag:
        pass
    else:
        for item in items:
            consume(item)
    return flag

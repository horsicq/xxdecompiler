# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def continuation(callback):
    try:
        value = callback(17)
    except LookupError:
        value = 23
    callback(29)
    return value


def else_suite(callback):
    try:
        value = callback(31)
    except LookupError:
        return 37
    else:
        return callback(value, 41)


def literal_handler(callback):
    try:
        return callback(43)
    except LookupError:
        return 47

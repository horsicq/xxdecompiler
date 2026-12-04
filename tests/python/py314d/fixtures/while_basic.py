# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def advance(value):
    while value:
        value = step(value)
    return value


def bounded(value, limit):
    while value < limit:
        value += 1
    return value

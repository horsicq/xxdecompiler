# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def loop_chain(value, rows):
    for i in range(len(rows)):
        if value == rows[i] != ':':
            return rows[i:]
    raise ValueError(value)


def loop_call(value, rows):
    for i in range(len(rows)):
        if value == rows[i] != ':':
            consume(rows[i])
    return False


def loop_long(a, b, rows):
    for value in rows:
        if a < value < b != 19:
            consume(value)
    return None

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def search(items, limit):
    value = 0
    while value < limit:
        if choose(value):
            value += 1
            continue
        if stop(value):
            break
        value += 1
    else:
        finish()
    return value


def nested(items, limit):
    while limit:
        for item in items:
            visit(item)
        limit -= 1
    return limit

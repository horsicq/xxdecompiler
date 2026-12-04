# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def forward_loop(flag, items):
    if flag:
        for item in items:
            record(item)
    else:
        record(flag)
    return flag


def forward_while(flag, current):
    if flag:
        while current:
            current = step(current)
        return current
    else:
        current = step(flag)
    return current


def loop_and_return(flag, items):
    if flag:
        for item in items:
            if item:
                return item
    else:
        return None
    return flag


def nested_loops(flag, rows):
    if flag:
        for row in rows:
            for value in row:
                record(value)
    else:
        record(rows)
    return flag

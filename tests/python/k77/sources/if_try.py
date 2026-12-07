# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""The last statement of a loop body is an if that holds a try statement."""


def f(rows, table):
    for row in rows:
        if row:
            try:
                table[row] = 5
            except KeyError:
                pass
    return table

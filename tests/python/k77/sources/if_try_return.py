# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An if with a try statement whose handler returns, threaded to the loop header."""


def f(rows, table):
    for row in rows:
        if row.ready:
            try:
                table.add(row)
            except ValueError:
                return row
    return None

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def outer_break(rows, check):
    while True:
        for row in rows:
            if check(row):
                break
        else:
            check(rows)
            continue
        break
    return rows

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def endings(rows, target):
    for row in rows:
        target.accept(row)
        if row:
            continue
    return target

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(items, read, first):
    try:
        for item in items:
            if not item:
                continue
            read(item)
    except first:
        read()

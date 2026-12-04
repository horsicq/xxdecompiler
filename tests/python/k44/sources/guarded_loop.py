# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(items, read, first, a, b):
    for item in items:
        try:
            read(item)
        except first:
            read()
        if a:
            if b:
                read(item)

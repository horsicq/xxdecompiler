# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(items, read, first, write):
    for item in items:
        try:
            value = read(item)
        except first:
            write(None)
        else:
            write(value)

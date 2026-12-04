# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(items, read, first):
    for item in items:
        try:
            read(item)
        except first:
            return item

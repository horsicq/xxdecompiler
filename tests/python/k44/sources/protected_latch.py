# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(read, first, a, b):
    try:
        if a:
            if b:
                read()
        else:
            read(a)
    except first:
        read(b)

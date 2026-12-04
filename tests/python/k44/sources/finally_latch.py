# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(read, a, b):
    try:
        if a:
            if b:
                read()
        else:
            read(a)
    finally:
        read(b)

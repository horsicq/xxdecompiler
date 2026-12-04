# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(manager, read, a, b):
    with manager:
        if a:
            if b:
                read()
        else:
            read(a)

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(read, first, flag):
    try:
        read()
    except first:
        if flag:
            read()
        raise

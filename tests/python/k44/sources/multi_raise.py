# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(read, first, second):
    try:
        read()
    except first:
        raise second
    except second:
        raise first

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(read, first):
    try:
        read()
    except first:
        return False
    return True

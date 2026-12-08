# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x, spawn, log):
    if x:
        try:
            spawn()
        except OSError:
            return 5
    else:
        log()
    return 0

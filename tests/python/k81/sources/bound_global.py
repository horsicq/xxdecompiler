# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(p, q):
    global n
    try:
        p()
    except KeyError as n:
        return q(n)
    q(1)

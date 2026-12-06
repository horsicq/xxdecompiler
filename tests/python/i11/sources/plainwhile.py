# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# I11: tested while loops whose final return loads a constant.


def keep(a, g):
    while a:
        a = g(a)
    return True


def flagged(a, g):
    while a:
        if g(a):
            break
        a = a - 1
    return False

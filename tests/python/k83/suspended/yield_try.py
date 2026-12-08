# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A generator suspends inside a try body with one handler."""


def f(rows, g):
    try:
        yield rows
    except KeyError:
        g()

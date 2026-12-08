# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A for loop delegates inside try and handles the failure."""


def f(rows, g):
    for row in rows:
        try:
            yield from row
        except (TypeError, ValueError):
            g(None)
            continue
        g(row)

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A generator suspends inside a with body."""


def f(lock, rows):
    with lock:
        yield rows
        yield len(rows)

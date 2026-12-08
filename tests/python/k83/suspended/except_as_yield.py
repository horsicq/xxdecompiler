# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A generator suspends inside a handler that binds the exception (its unbinding finally block)."""


def f(rows, g):
    try:
        g()
    except KeyError as e:
        yield e

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous generator yields inside its handler."""


async def f(g):
    try:
        g()
    except ValueError:
        yield 1

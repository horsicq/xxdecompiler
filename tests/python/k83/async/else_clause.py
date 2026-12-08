# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous for loop with an else suite."""


async def f(rows, g):
    async for row in rows:
        g(row)
    else:
        g(None)

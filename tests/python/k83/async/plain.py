# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous for loop with a call in its body."""


async def f(rows, g):
    async for row in rows:
        g(row)

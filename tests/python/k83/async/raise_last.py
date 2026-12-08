# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""The body ends with raise: the 3.6/3.7 pass keeps the inaccessible latch."""


async def f(rows, g):
    async for row in rows:
        g(row)
        raise g

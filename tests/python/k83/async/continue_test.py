# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A conditional continue returns to the iteration step."""


async def f(rows, g):
    async for row in rows:
        if row:
            continue
        g(row)

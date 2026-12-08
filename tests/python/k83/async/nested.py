# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Nested asynchronous for loops with unpacking targets."""


async def f(rows, g):
    async for a, b in rows:
        async for c in a:
            g(b, c)

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous list comprehension."""


async def f(rows):
    return [row * 2 async for row in rows]

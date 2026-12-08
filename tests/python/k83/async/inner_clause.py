# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous list comprehension with an inner asynchronous clause."""


async def f(rows):
    return [x async for a in rows async for x in a]

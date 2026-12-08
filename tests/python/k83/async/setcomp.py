# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous set comprehension with a filter."""


async def f(rows):
    return {row async for row in rows if row}

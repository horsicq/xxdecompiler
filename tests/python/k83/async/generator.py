# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous generator iterates asynchronously and yields."""


async def f(rows):
    async for row in rows:
        yield row + 1

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous for loop whose body is pass: the try-body jump is the back edge."""


async def f(rows):
    async for row in rows:
        pass

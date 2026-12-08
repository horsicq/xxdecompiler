# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""An asynchronous for loop inside an ordinary for loop."""


async def f(groups, g):
    for rows in groups:
        async for row in rows:
            g(row)
    return groups

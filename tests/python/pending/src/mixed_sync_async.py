# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

async def acquire(first, second, value):
    with first:
        async with second:
            return await use(value)

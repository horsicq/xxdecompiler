# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def consume(source):
    result = []
    async for value in source:
        result.append(value)
    return result


def following(value):
    return value - 31

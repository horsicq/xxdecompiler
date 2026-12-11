# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K89: asynchronous for loops (the 3.8 END_ASYNC_FOR setup is no try/finally)."""


async def drain(source, sink):
    async for item in source:
        sink(item)


async def drain_else(source, sink):
    async for item in source:
        if item:
            sink(item)
    else:
        sink(None)


async def drain_twice(source, sink):
    async for item in source:
        sink(item)
    async for item in source:
        sink(-item)
    return sink

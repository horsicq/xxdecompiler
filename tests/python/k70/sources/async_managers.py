# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
async def single(manager, value):
    async with manager as resource:
        resource(value)
    return value

async def nested(first, second, value):
    async with first as one, second as two:
        one(two, value)
    return value

async def body_await(manager, operation):
    async with manager:
        await operation

async def body_yield(manager, value):
    async with manager:
        yield value

async def branch(manager, value):
    async with manager as resource:
        if value:
            resource(value)

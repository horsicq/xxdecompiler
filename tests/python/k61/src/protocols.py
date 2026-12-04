# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original 3.11+ protocol coverage cases. Compile only."""


async def nested_async_exit(first, second, value):
    async with first:
        async with second:
            if value:
                return await use(value)


def split_group(action, handled):
    try:
        action()
    except* ValueError as error:
        handled(error)


def manager_continue(items, guard):
    for item in items:
        with guard:
            continue
    return items

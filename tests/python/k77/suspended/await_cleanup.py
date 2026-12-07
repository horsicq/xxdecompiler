# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A coroutine awaits inside the finally suite."""


async def f(lock, job):
    try:
        result = await job.start()
    finally:
        await lock.release()
    return result

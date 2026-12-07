# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A coroutine awaits inside the body of try/finally."""


async def f(lock, job):
    try:
        await job.start()
    finally:
        lock.release()
    return job

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K84 fixture: stack-size and constant-slot history. Compiled and compared, never executed."""


def spin():
    while True:
        ...


def last(rows):
    return sum(row[-1] for row in rows)


def lasts(rows):
    return list(row[-1] for row in rows)


async def wait_value(task):
    """Wait for a task."""
    return await task.result()


async def wait_plain(task):
    return await task


async def wait_bind(task):
    done = await task
    return done


def call_keywords(func, options):
    return func(**options)

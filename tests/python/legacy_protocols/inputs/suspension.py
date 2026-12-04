# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def exchange(value):
    received = yield value
    yield received


def delegate(values):
    result = yield from values
    return result


async def waiting(value):
    return await value


async def producing(value):
    yield value


def generated(values):
    return (item + 1 for item in values if item)

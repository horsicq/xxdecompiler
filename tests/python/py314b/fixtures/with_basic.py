# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def plain(a, b):
    with a as x:
        b(x)
    return 1


def bare(a):
    with a:
        pass


def returns(a):
    with a:
        return 5


def returns_value(a, b):
    with a as x:
        return b(x)


def nested(a, b):
    with a, b as y:
        y()




def attr_manager(a):
    with a.lock:
        a.n += 1


async def coroutine(a):
    async with a as y:
        await y.run()


async def coroutine_return(a, b):
    async with a as x:
        return b(x)


def generator(a, s):
    with a:
        for i in s:
            yield i

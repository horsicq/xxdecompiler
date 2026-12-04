# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
import threading


def lock_counter(state, lock):
    with lock:
        state.count += 1
        return state.count


def many(a, b, c):
    with a as x, b as y, c:
        x.go(y)


def tuple_target(a):
    with a as (x, y):
        return x + y


def attr_target(a, obj):
    with a as obj.value:
        pass


def with_in_try(a, b):
    try:
        with a:
            b()
    except OSError:
        return None
    return 1


def loop_break(a, items):
    for x in items:
        with a:
            if x:
                break
    return items


def for_with_end(a, items):
    for x in items:
        with a:
            x.run()


def return_string(a):
    with a:
        return 'done'


def return_none(a):
    with a:
        return


def nested_blocks(a, b):
    with a:
        with b:
            pass
        a.after()


class Holder:

    def method(self):
        with self.lock:
            return self.value


async def awaited(a, b):
    async with a:
        await b
    return 2


async def mixed(a, b):
    async with a as x:
        with b as y:
            await x(y)


def generator(a, items):
    with a:
        yield from items


lock = threading.Lock()
with lock:
    counter = 1

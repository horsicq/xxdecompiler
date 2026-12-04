# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# These are compile-only inputs. Missing imports and calls are never run.
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()

import invented_module as dependency


def imported_call(value):
    return dependency.transform(value)


def power(value):
    return (-1) ** value


def parameters(a, /, b, *items, key, **options):
    return a, b, items, key, options


class Opaque:
    with guard:
        try:
            action()
        finally:
            if guard:
                cleanup()

    def good(self, value):
        return self.__value + value

    def cell(self):
        return __class__

    def implicit_cell(self):
        return super()


def enclosing(seed):
    def child(value):
        return seed + value
    return child


anonymous = lambda value: value + 2

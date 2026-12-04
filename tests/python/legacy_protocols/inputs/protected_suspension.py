# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def protected(value):
    try:
        yield value
    except ValueError:
        return


def expanded(callback, values, options):
    yield callback(7, *values, **options)


def keyword_only(callback, options):
    yield callback(**options)


def following(value):
    return value * 29

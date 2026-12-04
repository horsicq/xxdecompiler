# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def required(value):
    assert value
    return value


def message(value, detail):
    assert value, detail


def explicit(value):
    if not value:
        raise AssertionError


assert available
assert available, detail


def expanded_error(condition, *messages):
    if not condition:
        raise AssertionError(*messages)


def pair_error(condition, first, second):
    if not condition:
        raise AssertionError(first, second)


def indirect_message(condition, render, parts):
    assert condition, render(*parts)

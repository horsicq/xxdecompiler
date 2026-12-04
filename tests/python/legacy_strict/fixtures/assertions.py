# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
assert available


def require(value):
    assert value
    return value


def require_message(value, message):
    assert value, message
    return value


def require_pair(left, right):
    assert left and right
    return left


def require_never():
    assert False, 'unavailable'


def explicit_keyword(condition, detail):
    if not condition:
        raise AssertionError(detail=detail)


def assertion_then_loop(condition, items):
    assert condition
    for item in items:
        consume(item)


def assertion_in_loop(items):
    for item in items:
        assert item
        consume(item)

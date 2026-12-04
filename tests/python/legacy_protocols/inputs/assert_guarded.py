# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def implication(first, second, render):
    assert not first or render(second)


def conjunction(first, second):
    assert first and second
    return second


def guarded(content, kind):
    if content is not None:
        assert isinstance(content, kind), repr(content)
    return content


def following(value):
    return value * 41

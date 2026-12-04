# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
RETAINED = (1 << 64) + 1


def before(value):
    return value


def first(value: int) -> int:
    return value


def middle(value):
    return value


def second(value: str, *, alternate: str = '') -> str:
    return value


def after(value):
    return value

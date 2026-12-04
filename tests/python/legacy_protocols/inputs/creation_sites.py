# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def defaults(value=11, *, mark=True):
    yield value
    yield mark


def annotated(value: int) -> int:
    yield value


@decorate
def decorated(value):
    yield value

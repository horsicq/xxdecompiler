# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A with statement in a loop body of a generator."""


def f(rows, lock):
    for row in rows:
        with lock:
            yield row
    yield None

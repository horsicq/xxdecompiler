# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""try/finally in a loop body of a generator."""


def f(rows, lock):
    for row in rows:
        try:
            yield row
        finally:
            lock.release()

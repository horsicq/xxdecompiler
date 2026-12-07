# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A generator suspends inside the body of try/finally."""


def f(lock, rows):
    lock.acquire()
    try:
        yield rows
        yield len(rows)
    finally:
        lock.release()

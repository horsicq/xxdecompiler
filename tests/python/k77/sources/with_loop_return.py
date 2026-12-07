# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A loop inside a with body; the test ends the loop body and its suite returns."""


def f(rows, lock, probe):
    with lock:
        for row in rows:
            found = probe(row)
            if found:
                return found

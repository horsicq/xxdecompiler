# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A generator suspends inside a with body that binds its manager."""


def f(path, opened):
    with opened(path) as handle:
        yield handle.read()
    yield path

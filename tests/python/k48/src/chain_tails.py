# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K48: chained comparisons whose cleanup copies a raise suffix."""


def combine(delta, maximum, build):
    if 0 < delta.days <= maximum:
        return build(delta.days)
    raise OverflowError("result out of range")


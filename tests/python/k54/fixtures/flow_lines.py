# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def multiline(flag, prefix, left, right):
    return apply(
        prefix,
        left if flag else right,
    )


def ordered(flag, first, second, left, right):
    return apply(
        first,
        second,
        left if flag else right,
    )

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def inactive_return():
    """The late compiler keeps constants from an eliminated return."""
    if False:
        return 17
    return 23


def folded_expression():
    return 29 if True else 31


def zero_test():
    """Keep the integer zero distinct from False."""
    if 0:
        return 37
    return 41

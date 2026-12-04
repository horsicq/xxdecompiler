# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def absent(value):
    """A 3.11 None comparison keeps a constant without a load."""
    if value is None:
        return 17
    return 23


def later_none(value, callback):
    """A later None use preserves its early comparison allocation."""
    if value is None:
        raise LookupError(29)
    return callback(None, 31)


def numbered(value):
    """Place the retained None slot after an earlier integer."""
    number = 37
    if value is not None:
        number += 41
    return number

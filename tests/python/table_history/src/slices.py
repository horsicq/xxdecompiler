# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def guarded_prefix(data, boundary):
    """Keep the omitted lower bound between two independent constants."""
    if boundary:
        width = 17
    else:
        width = 23
    return data[:width] or 'empty'


def guarded_suffix(data, boundary):
    """Keep the omitted upper bound after the explicit lower bound."""
    if boundary:
        return data[29:] or 'missing'
    return data[31:] or 'absent'


def full_slice(data, active):
    if active:
        data = data[:]
    return data or 37


def stepped(data, active):
    if active:
        return data[2:19:None]
    return data[3:23:-1]

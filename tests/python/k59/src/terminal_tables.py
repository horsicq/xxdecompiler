# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def terminal_else(obj):
    "Terminal branch allocation."
    if obj.ready:
        obj.ready = False
        obj.wake()
    else:
        raise ValueError('not ready')


def terminal_chain(obj):
    "Nested terminal branches."
    if obj.first:
        obj.one()
    elif obj.second:
        obj.two()
    else:
        raise LookupError('neither branch')


def terminal_follow(obj):
    "An explicit source return keeps another pool history."
    if obj.ready:
        obj.wake()
        return
    raise ValueError('not ready')

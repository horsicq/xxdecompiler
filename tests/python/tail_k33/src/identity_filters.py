# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Identity and membership filters of comprehensions used as call arguments."""


def members(xs, keep, emit):
    return emit([x for x in xs if x in keep])


def strangers(xs, keep, emit):
    return emit([x for x in xs if x not in keep])


def same(xs, marker, emit):
    return emit([x for x in xs if x is marker])


def others(xs, marker):
    return [x for x in xs if x is not marker]


def checked(xs, marker, emit):
    return emit({x.name: x for x in xs if x.live and x is not marker})


def text(parts, marker):
    return ''.join([part for part in parts if part and part is not marker])

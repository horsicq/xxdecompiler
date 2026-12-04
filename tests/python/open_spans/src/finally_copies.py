# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""A finally suite that reads a local bound inside its try suite."""


def swap_setting(owner, defaults):
    try:
        hold = owner.mode
        owner.mode = owner.plain()
        owner.load({owner.name: defaults})
    finally:
        owner.mode = hold


def swap_pair(owner, left, right):
    try:
        first = owner.take(left)
        second = owner.take(right)
        owner.join(first, second)
    finally:
        owner.give(first, second)

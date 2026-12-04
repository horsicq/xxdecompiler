# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""While loops whose condition is a None test."""


def walk(frame, visit):
    while frame is not None:
        visit(frame)
        frame = frame.back


def fill(slot, make):
    while slot is None:
        slot = make()
    return slot


def depth(node):
    count = 0
    while node.parent is not None:
        node = node.parent
        count += 1
    return count

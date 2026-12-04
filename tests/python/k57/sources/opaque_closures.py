# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Original compile-only probes with opaque protected generator parents."""


def parameter_cell(value):
    def parameter_child(delta):
        return value + delta
    try:
        yield parameter_child
    finally:
        value += 1


def assigned_cells(left, right):
    captured_left = left
    captured_right = right
    def pair_child(delta=1):
        return captured_left + captured_right + delta
    try:
        yield pair_child
    finally:
        captured_left += 1


def nested_cells(value):
    def middle(delta):
        adjusted = value + delta
        def leaf(amount):
            return value + adjusted + amount
        try:
            yield leaf
        finally:
            adjusted += 1
    try:
        yield middle
    finally:
        value += 1

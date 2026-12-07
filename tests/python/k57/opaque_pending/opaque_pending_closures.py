# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I12: opaque protected generator parents that stay fallbacks: each finally
suite changes the pending exit, which the 3.6-3.8 shared-cleanup plan and the
3.9 suspension guard refuse. Compile only."""


def parameter_cell(value):
    def parameter_child(delta):
        return value + delta
    try:
        yield parameter_child
    finally:
        if value:
            return


def assigned_cells(left, right):
    captured_left = left
    captured_right = right
    def pair_child(delta=1):
        return captured_left + captured_right + delta
    try:
        yield pair_child
    finally:
        if captured_left:
            return


def nested_cells(value):
    def middle(delta):
        adjusted = value + delta
        def leaf(amount):
            return value + adjusted + amount
        try:
            yield leaf
        finally:
            if adjusted:
                return
    try:
        yield middle
    finally:
        if value:
            return

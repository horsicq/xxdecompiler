# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I12: generator expressions below parents that stay fallbacks (pending exit
changed in the finally suite). Compile only."""


def generator_parent(value, items):
    expression = (value + item for item in items if item)
    try:
        yield expression
    finally:
        if value:
            return


def plain_generator_parent(items):
    expression = (item * 2 for item in items if item)
    try:
        yield expression
    finally:
        if consume(items):
            return

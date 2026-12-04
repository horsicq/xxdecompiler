# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def generator_parent(value, items):
    expression = (value + item for item in items if item)
    try:
        yield expression
    finally:
        value += 1


def plain_generator_parent(items):
    expression = (item * 2 for item in items if item)
    try:
        yield expression
    finally:
        consume(items)

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K42: the empty positional tuple of a keyword-only expanded call is allocated after code generation.


def open_selected(mode="r", **options):
    name = Dialog(**options).show()
    if name:
        return open(name, mode)
    return None


def build(options):
    made = factory(**options)
    if made:
        return made.finish(7)
    return None

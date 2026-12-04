# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def emitted(rows):
    for item in rows:
        if item is not None:
            yield item + 13


def selected(rows):
    for item in rows:
        if item:
            if ready(item):
                yield item


def explicit_continue(rows):
    for item in rows:
        if not item:
            continue
        yield item

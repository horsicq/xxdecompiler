# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Comprehension filters whose rejection edges depend on the line of a comparison."""


def joined(parts, marker):
    return ''.join([part
                    for part in parts
                    if part and part is not marker])


def visible(names, reserved):
    return [str(name) for name in names
            if not name.startswith('_') and
            name not in reserved]


def components(text, splitter):
    return [x for x in splitter(text)
            if x and x != '.']


def entries(names):
    return [entry[:-3] for entry in names if
            entry.endswith('.py') and entry[0] != '_']


def chosen(items, limit):
    return {item.key: item for item in items if item.ready
            and item.size and item.size < limit and item.owner}


def unique(items, seen):
    return {item for item in items if item
            if item not in seen}

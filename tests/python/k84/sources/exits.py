# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K84 fixture: conditional values after an unfactored statement exit. Compiled only."""


def host(entry):
    name = entry.info[0]
    if not name:
        return None
    mark = '%' if isinstance(name, str) else b'%'
    name, sep, zone = name.partition(mark)
    return name.lower() + sep + zone


def listing(root, hidden):
    try:
        names = scan(root)
    except OSError:
        return []
    if not hidden:
        names = [x for x in names if x[0] != '.']
    return names


def render(item):
    if item.kind is None:
        return item.text
    sep = ', ' if item.wide else ','
    return sep.join(item.parts)

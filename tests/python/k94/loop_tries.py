# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K94 fixture: 3.14 loops around exception-protected suites (compile only)."""



def first_key(table, keys):
    for key in keys:
        try:
            return table[key]
        except KeyError:
            pass
    return table.fallback(keys)


def skip_bad(rows, out):
    for row in rows:
        try:
            value = int(row)
        except ValueError:
            continue
        out.append(value)
    return out


def after_listing(items, limit):
    names = [item.name for item in items]
    while len(names) > limit:
        try:
            names.pop(0)
        except IndexError:
            pass
    return names


def poll(queue, sink):
    while queue:
        try:
            item = queue.pop()
        except IndexError:
            pass
        sink.append(queue)
    return sink


def gen_poll(queue, sink):
    while queue:
        try:
            item = queue.pop()
        except IndexError:
            pass
        yield sink

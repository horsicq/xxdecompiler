# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Suites whose inaccessible compiler jump or implicit exit needs a placement proof."""


def chain_exit(kind, value):
    if kind == 'text':
        return str(value)
    elif kind == 'number':
        return int(value)
    else:
        return None


def nested_else_exit(first, second):
    if first:
        if second:
            raise ValueError(second)
        return first
    else:
        first = second + 1
        if first < 0:
            raise ValueError(first)
        return first


def loop_tail_else(items, marker):
    for item in items:
        found = item.get(marker)
        if found is marker:
            continue
        if isinstance(found, tuple):
            return False
        elif isinstance(found, list):
            return item
        else:
            return False
    return marker


def loop_threaded_else(queue, sink, keep):
    while queue:
        head = queue[0]
        if head == '--':
            del queue[0]
            return
        elif head[:2] == '--':
            sink.long(queue)
        elif head[:1] == '-' and len(head) > 1:
            sink.short(queue)
        elif keep:
            sink.append(head)
            del queue[0]
        else:
            return


def inner_else_before_join(node, table):
    if node.kind == 1:
        return table.leaf(node)
    elif node.kind == 2:
        value = node.value
        if value.isupper():
            if value not in table:
                raise KeyError(value)
            return table[value]
        else:
            if value == 'any':
                kind = None
            elif not value.startswith('_'):
                kind = getattr(table, value, None)
            return table.node(kind, value)
    elif node.value == '(':
        return table.group(node)
    assert False, node


def raise_then_return(size, data, formats):
    if size in formats:
        return formats[size]
    else:
        if not size or len(data) != size:
            raise ValueError(size)
        return tuple(data)


def flat_returns(a, b):
    if a:
        return 1
    if b:
        return 2
    return 3

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K42: `while x is not None` loops whose test is cloned into the latch (3.12/3.13).


def outermost(node):
    while node.parent is not None:
        node = node.parent
    return node


def find_indentation(node):
    while node is not None:
        if node.kind == 1 and len(node.children) > 2:
            indent = node.children[1]
            if indent.kind == 2:
                return indent.value
        node = node.parent
    return ""


def count_until_none(source):
    total = 0
    item = source.first()
    while item is None:
        total += 1
        item = source.next()
    return total

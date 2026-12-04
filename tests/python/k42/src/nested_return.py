# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K42: a value return inside nested loops pops every iterator.


def find_value(tokens):
    for token in tokens:
        for part in token:
            if part.kind == 'value':
                return part.text
    return ''


def find_deep(groups):
    for group in groups:
        for row in group:
            for cell in row:
                if cell:
                    return cell
    return None


def find_in_while(queue):
    while queue:
        batch = queue.pop()
        for item in batch:
            if item.ready:
                return item
    return None

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def disjunction(items, check):
    return [item for item in items if item or check(item)]

def alternatives(items, first, second):
    return {item for item in items if item or first(item) or second(item)}

def select(items, check):
    return [item if check(item) else -item for item in items]

def mapping(items, check):
    return {item: item or check(item) for item in items}

def nested(items, other, check):
    return [(left, right) for left in items if left or check(left) for right in other if right]

def closure(items, check):
    def build():
        return [item if check(item) else None for item in items]
    return build

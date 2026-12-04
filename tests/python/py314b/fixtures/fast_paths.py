# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def all_return(items):
    return all(x for x in items)


def any_branch(items):
    if any(x > 1 for x in items):
        return 1
    return 2


def tuple_assign(items, n):
    values = tuple(x + n for x in items)
    return values


def nested_arg(items):
    print(items, tuple(x for x in items))


def negated(items):
    if not all(x for x in items if x):
        return None
    return items


def plain_calls(items):
    return all(items), any([x for x in items]), tuple(items)


total = any(x for x in range(3))

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K100 one-fact near misses of the protected positive membership suite (compile only; never imported or executed).


def while_scan(items, known):
    try:
        while items:
            item = items.pop()
            if item in known:
                return item
    except KeyError:
        pass
    return None


async def async_scan(items, known):
    try:
        async for item in items:
            if item in known:
                return item
    except KeyError:
        pass
    return None


def nested_break(groups, known):
    try:
        for group in groups:
            for item in group:
                if item in known:
                    break
    except KeyError:
        pass

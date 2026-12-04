# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K53 fixture: a conditional value after an if whose body leaves the loop
# iteration with continue or break.


def weights(entries, pattern):
    table = {}
    for entry in entries:
        match = pattern.match(entry)
        if not match:
            continue
        weight = match.group(2)
        weight = float(weight) if weight else 1.0
        table[match.group(1)] = weight
    return table


def first_pairs(pairs):
    seen = []
    for index, pair in enumerate(pairs):
        key, sep, value = pair.partition('=')
        if not key:
            if index == 0:
                break
            else:
                continue
        value = value.strip() if sep else None
        seen.append((key, value))
    return seen

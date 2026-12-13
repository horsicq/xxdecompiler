# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K100: an identity/membership test whose suite ends a for-loop body, in code that owns exception entries
# (compile only; never imported or executed).


def first_known(items, known):
    try:
        for item in items:
            if item in known:
                return item
    except KeyError:
        pass
    return None


def lookup_fallback(table, wanted):
    try:
        return table.find(wanted)
    except ValueError:
        for key in table.values():
            if key.name is wanted:
                return key.slot
        raise


def guarded_append(lock, items, seen):
    with lock:
        for item in items:
            if item not in seen:
                seen.append(item)
                break


def protected_body(items, known, out):
    for item in items:
        if item in known:
            try:
                out.append(item)
            except KeyError:
                break


def copy_pairs(memo, first, second):
    result = [value for value in second]
    try:
        return memo[id(first)]
    except KeyError:
        pass
    for left, right in zip(first, second):
        if left is not right:
            result = tuple(result)
            break
    else:
        result = first
    return result


def in_try_body(items, known):
    for item in items:
        try:
            if item in known:
                return item
        except TypeError:
            pass
    return None


def first_above(items, limit):
    try:
        for item in items:
            if item > limit:
                return item
    except KeyError:
        pass
    return None

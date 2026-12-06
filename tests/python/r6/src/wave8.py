# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# R6 seeds: small original functions with the shapes of the wave-8 proofs (K63, K64, K65).
# They are compiled and edited only, never imported or executed.
def rotate_three(first, second, third):
    first, second, third = second, third, first
    return first - second * third


def rotate_new(left, right):
    low, high, mid = right, left, left + right
    return low + high + mid


def rotate_two(left, right):
    left, right = right, left
    return left - right


def rotate_attr(holder, left, right):
    holder.low, holder.high = left, right
    return holder


def listed(rows, scale):
    return [row * scale for row in rows if row]


def keyed(rows):
    return {key: value for key, value in rows if key}


def nested_rows(grid, blank):
    return [[cell for cell in row if cell != blank] for row in grid]


def opaque_parent(rows, limit):
    picked = [row for row in rows if row < limit]
    try:
        yield picked
    finally:
        limit += 1


def opaque_closure(rows, limit):
    picked = {row + limit for row in rows}
    try:
        yield picked
    finally:
        rows.clear()


def typed_else(fetch, handle):
    try:
        fetch()
    except ValueError:
        handle(1)
    except KeyError:
        handle(2)
    else:
        handle(3)
    handle(4)


def typed_else_return(fetch, handle):
    try:
        value = fetch()
    except ValueError:
        return 0
    except KeyError:
        handle(2)
    else:
        handle(value)
    return 1


def handler_raise_tail(fetch, key):
    try:
        value = fetch(key)
    except KeyError:
        raise ValueError(key)
    return value


def bare_return(fetch, key):
    try:
        value = fetch(key)
    except:
        return 5
    return value


def two_tests_raise(flag, other, key, report):
    if flag:
        if other:
            report(key)
        raise ValueError(key)
    else:
        report(flag)
    report(11)
    return key


def loop_continue(rows, report):
    for row in rows:
        try:
            report(row)
        except ValueError:
            continue
        report(-row)
    return rows


def else_after_return(text, width):
    if width:
        return text
    else:
        text = text.strip()
    return text


def filtered(rows, blank):
    return [part for part in rows if part and part != blank]

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K75: loops whose last statement leaves them, so the compiler latch is
# inaccessible or deleted, and loop tests that are negated or end in assert.


def first_item(items):
    found = None
    for item in items:
        found = item
        break
    return found


def first_true(items):
    for item in items:
        if item:
            return item
        break


def nested_first(rows):
    for row in rows:
        for cell in row:
            if cell:
                return cell
            break


def one_pass(log):
    while True:
        log.append('once')
        break
    log.append('after')


def one_pass_numeric(log):
    while 1:
        log.append(1)
        break


def inner_once(rows, log):
    for row in rows:
        while True:
            log.append(row)
            break


def pop_entry(table):
    for key in table.keys():
        value = table[key]
        del table[key]
        return key, value
    raise KeyError


def checked(rows):
    for row in rows:
        assert row, 'empty row'
        assert row[0] == row[0]


def checked_tail(rows, flag):
    for row in rows:
        if flag:
            assert row, 'flag row'
        else:
            row = 1
    return flag


def until_found(node, limit):
    while not node.found:
        limit -= 1
        node = node.parent
    return node


def leaf_line(node):
    while not isinstance(node, int):
        if not node.children:
            return None
        node = node.children[0]
    return node


def skip_or_stop(a, b):
    while a:
        if b:
            continue
        return False
    return True


def wait_forever(flag):
    if flag:
        while True:
            pass
    return flag


for value in (1, 2):
    assert value is not None, 'module row'
    assert value == value

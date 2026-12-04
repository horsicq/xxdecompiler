# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""Constant-test loops: left by break, return or raise only."""


def until_none(queue):
    while 1:
        item = queue.get()
        if item is None:
            break
        queue.done(item)
    return queue


def until_return(queue):
    while True:
        item = queue.get()
        if item is None:
            return 0
        queue.done(item)


def skip_and_break(queue, count):
    while True:
        count -= 1
        if count:
            continue
        if queue:
            break
    queue.close()


def forever(queue):
    while 1:
        queue.step()


def nested(rows, limit):
    while True:
        row = rows.next()
        for cell in row:
            if cell > limit:
                return cell
        if not row:
            raise ValueError(limit)


def tail_test(queue, out):
    while True:
        item = queue.pop()
        if item is None:
            return out
        if item.ok:
            out.append(item)

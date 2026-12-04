# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def plain(items, consume):
    for item in items:
        consume(item)


def exhausted(items, consume, finish):
    for item in items:
        consume(item)
    else:
        finish()


def until(condition, consume, finish):
    while condition():
        consume()
    else:
        finish()


def nested_branch(left, right, reject):
    if left:
        if not right:
            reject()


def selected_loop(enabled, values, consume, finish):
    if enabled:
        for value in values:
            consume(value)
    else:
        finish()
    return enabled

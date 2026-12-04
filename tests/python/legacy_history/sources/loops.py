# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def nested(items, consume):
    for outer in items:
        for inner in items:
            consume(outer, inner)


def exhaustion(items, consume):
    for item in items:
        consume(item)
    else:
        consume(None)


def conditional(condition, step, done):
    while condition():
        step()
    else:
        done()


def breaks(items, stop, consume):
    for item in items:
        if stop(item):
            break
        consume(item)
    else:
        consume(None)


def continues(items, consume):
    for item in items:
        if item:
            continue
        else:
            consume(item)


def returning(items, consume):
    for item in items:
        if item:
            return item
        else:
            consume(item)
    return None

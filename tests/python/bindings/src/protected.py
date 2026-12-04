# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


def protected_return(value):
    try:
        return value + 1
    except ValueError:
        return 0


def protected_store(value):
    try:
        result = transform(value)
    except ValueError:
        result = value
    return result


def protected_else(value):
    try:
        transform(value)
    except ValueError:
        return 0
    else:
        return value + 1


def protected_bare(value):
    try:
        return transform(value)
    except:
        return value


def protected_loop_marker(obj):
    while True:
        try:
            value = obj.next()
        except ValueError:
            continue
        consume(value)

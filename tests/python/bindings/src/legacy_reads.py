# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
with guard:
    try:
        action()
    finally:
        if guard:
            cleanup()


def argument_read(obj):
    return consume(obj.value)


def keyword_call(obj, value):
    return obj.transform(value=value)


def expanded_call(obj, values):
    return obj.transform(*values)


def unrelated_read(obj, value):
    item = obj.value
    return consume(item, value)


def comprehension_owner(values):
    return [item for item in values if item.ready()]


def generator_owner(values):
    return consume(item.ready() for item in values)

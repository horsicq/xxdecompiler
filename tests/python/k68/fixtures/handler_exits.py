# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def empty_handler(flag, receiver):
    try:
        value = receiver.value
    except LookupError:
        return
    if flag:
        receiver.record(value)
    receiver.finish()


def effectful_handler(receiver):
    try:
        value = receiver.value
    except LookupError:
        receiver.failed()
        return
    receiver.finish(value)


def multiple_handlers(receiver):
    try:
        value = receiver.value
    except LookupError:
        return
    except ValueError:
        receiver.failed()
        return
    receiver.finish(value)


def nested_handler(flag, receiver):
    if flag:
        try:
            value = receiver.value
        except LookupError:
            return
        receiver.finish(value)


def real_else(receiver):
    try:
        value = receiver.value
    except LookupError:
        return
    else:
        receiver.finish(value)

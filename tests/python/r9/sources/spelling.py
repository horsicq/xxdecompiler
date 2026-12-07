# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def member_decision(item, values, ready, emit):
    if item in values:
        if ready:
            emit(item)


def identity_decision(left, right, ready, emit):
    if left is right:
        if ready:
            emit(left)


def ordinary_call(receiver, value):
    return receiver.work(value)


def import_shadow(codec, value):
    return codec.work(value)


def negative_member(item, values):
    return item not in values


def different_lambdas():
    return [lambda a: a, lambda a: a + 1]


def explicit_tuple(target, keywords):
    return target(*(23,), **keywords)


def common_exit(first, second, action):
    if first:
        if second:
            return first
    action()


def genuine_else(first, second, action):
    if first:
        if second:
            return first
    else:
        action()


def bound_local(flag, source):
    if flag:
        result = source()
    else:
        result = source(1)
    return result


def maybe_bound(flag, source):
    if flag:
        result = source()
    return result


def short_handler(value):
    try:
        result = call(value)
    except Error:
        return value
    return result


def empty_manager(manager):
    with manager:
        pass


def constant_in_manager(manager):
    with manager:
        return 'retained'


def constant_after_manager(manager):
    with manager:
        touch()
    return 'retained'


def with_loop(manager, values):
    for value in values:
        with manager:
            step(value)


def constant_line(value):
    42
    return value


def double_negation(items, attrs):
    for key in items:
        if not not key not in attrs:
            continue
        touch(key)


def forever_manager(manager):
    while True:
        with manager:
            step()

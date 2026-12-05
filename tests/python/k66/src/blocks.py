# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""K66 compile-only seeds: block-stack protected shapes for Python 3.6-3.10 (never executed)."""


def plain_except(a):
    try:
        a.x()
    except KeyError:
        a.r()


def except_else(a):
    try:
        a.x()
    except KeyError:
        a.r()
    else:
        a.e()
    a.z()


def named_handler(a):
    try:
        a.x()
    except OSError as err:
        a.r(err)
    a.z()


def two_handlers(a):
    try:
        a.x()
    except KeyError:
        return 1
    except (OSError, ValueError):
        a.r()
    return 2


def bare_reraise(a):
    try:
        a.x()
    except:
        a.r()
        raise


def finally_plain(a):
    try:
        a.x()
    finally:
        a.f()
    a.z()


def finally_return(a):
    try:
        return a.x()
    finally:
        a.f()


def except_finally(a):
    try:
        a.x()
    except KeyError:
        a.r()
    finally:
        a.f()


def with_plain(a):
    with a.m():
        a.x()
    a.z()


def with_as(a):
    with a.m() as h:
        h.x()


def with_return(a):
    with a.m() as h:
        return h.x()


def with_try(a):
    with a.m():
        try:
            a.x()
        except KeyError:
            a.r()


def nested_with(a, b):
    with a:
        with b:
            a.x(b)
    return a


def loop_try_break(items):
    for item in items:
        try:
            item.x()
        except KeyError:
            break
        item.y()


def loop_try_continue(items):
    for item in items:
        try:
            item.x()
        except KeyError:
            continue
        item.y()
    return items


def while_try(a):
    while a.more():
        try:
            a.x()
        except OSError:
            a.r()
        else:
            a.e()


def if_in_try(a, b):
    try:
        if b:
            a.x()
        else:
            a.y()
    except KeyError:
        a.r()
    a.z()


def try_in_if(a, b):
    if b:
        try:
            a.x()
        except KeyError:
            a.r()
    else:
        a.y()


def try_return_value(a):
    try:
        value = a.x()
    except KeyError:
        return None
    return value


def finally_in_loop(items):
    for item in items:
        try:
            item.x()
        finally:
            item.close()


def with_in_try(a):
    try:
        with a.m():
            a.x()
    except OSError:
        a.r()


async def async_with(a):
    async with a.m() as h:
        await h.x()


async def async_try(a):
    try:
        await a.x()
    except KeyError:
        a.r()

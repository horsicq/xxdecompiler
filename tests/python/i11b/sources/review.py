# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
"""I11b: original examples for the checks of the K76 review (3.10-3.14).

Compile-only fixture: nothing here is imported or executed by the tests.
"""


# 3.12: the continuation behind an else suite that ends with a loop is a short
# exit block; CPython copies it into the handler, so no try-end marker is kept.
def else_loop_return(items, first, second, show):
    try:
        first(0)
    except ValueError:
        second(1)
    else:
        for item in items:
            show(item)
    return 9


def else_while_assign(items, first, second, show):
    try:
        first(0)
    except ValueError:
        second(1)
    else:
        while items:
            show(items)
    done = 1


# 3.12: the same with a longer continuation keeps its marker.
def else_loop_call(items, first, second, show):
    try:
        first(0)
    except ValueError:
        second(1)
    else:
        for item in items:
            show(item)
    show(9)


# A case body that ends with an infinite loop leaves through its break to the
# join behind the match statement.
def case_forever(tag, test, effect, other, after):
    match tag():
        case 1:
            while True:
                if test():
                    break
                effect()
        case 2:
            other()
    after()


# An infinite loop as the last statement of a for body.
def for_forever(items, test, effect):
    for x in items:
        while True:
            if test(x):
                continue
            effect(x)


# An infinite loop as the last statement of an if arm inside a for body; the
# compiler threads its break to the for header.
def arm_forever(items, flag, test, effect, other):
    for x in items:
        if flag:
            while True:
                if test():
                    break
                effect()
        else:
            other()


# Handlers that end with an if: inside a while loop the fall-through exit is
# the uninterruptible jump (3.13); inside a for loop it is threaded through
# the interruptible latch.
def while_handler_if(items, flag, f, g):
    while items:
        try:
            f(items)
        except ValueError:
            if flag:
                g(items)


def for_handler_if(items, flag, f, g):
    for x in items:
        try:
            f(x)
        except ValueError:
            if flag:
                g(x)


def while_handler_if_continue(items, flag, f, g):
    while items:
        try:
            f(items)
        except ValueError:
            if flag:
                continue
            g(items)


# A protected if whose body returns: the join keeps a marker on 3.12+.
def try_if_return(flag, show):
    try:
        if flag:
            show(flag)
            return 1
    except ValueError:
        return 2
    show(3)

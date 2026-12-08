# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K82: a constant `while` loop that ends an if suite (3.6/3.7 thread its
# SETUP_LOOP target through the suite's end jump).


def serve(flag, poll, state):
    if flag:
        while 1:
            poll()
    else:
        state = 1
    return state


def guarded(flag, poll, state):
    if flag:
        while 1:
            try:
                poll()
            except OSError:
                state = 1
    else:
        state = 2
    return state


def forever(flag, poll, state):
    if flag:
        while True:
            try:
                poll()
            except OSError:
                state = 3
    return state

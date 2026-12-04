# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def nested_return(a, b, call):
    if a:
        if b:
            return b
        call(a)
    return call

def nested_raise(a, b, call):
    if a:
        if b:
            raise ValueError(b)
        call(a)
    return call

def alternating_returns(a, b, c, call):
    if a:
        if b:
            return b
        call(a)
    else:
        if c:
            return c
        call(b)
    return call

def several_guards(a, b, c, call):
    if a:
        if b:
            return b
        if c:
            raise ValueError(c)
        call(a)
    return call

def conditional_after_guard(a, b, call):
    if a:
        if b:
            return b
        call(a)
    return a if b else call

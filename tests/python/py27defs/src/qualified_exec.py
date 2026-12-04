# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def qualified(a, source, namespace):
    exec source in namespace
    def inner():
        return a
    return inner

def explicit_none(a, source):
    exec source in None
    return lambda: a

def exec_generator(source, namespace):
    exec source in namespace
    yield 1

def star_generator():
    from math import *
    yield 1

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def first(value):
    "Slice allocation starts after a real docstring."
    return value[:-3]

def last(value):
    "The end bound introduces None after the negative integer."
    return value[-3:]

def step(value):
    "The explicit third endpoint must keep a three-argument slice."
    return value[None:None:None]

def nested(value):
    "Slices inside a branch retain their constant slots."
    if value:
        return value[1:]
    return value[:2]

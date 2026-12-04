# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def generated(xs,ys):
    return (x+y for x in xs if x for y in ys if y)

def sets(xs):
    return {x+1 for x in xs if x}

def mapping(xs):
    return {key(x): value(x) for x in xs}

def nested(xs):
    return ((y for y in x) for x in xs)

module_set = {x for x in source}
module_dict = {x: x+1 for x in source if x}

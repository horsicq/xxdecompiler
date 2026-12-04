# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
pick = lambda flag, yes, no: yes if flag else no
called = lambda flag, a, b: consume(a) if flag else consume(b)
compared = lambda value, a, b: a if value < 5 else b
negated = lambda flag, a, b: a if not flag else b
false_pick = lambda a, b: a if False else b
none_pick = lambda a, b: a if None else b
zero_pick = lambda a, b: a if 0 else b
float_pick = lambda a, b: a if 0.0 else b
empty_pick = lambda a, b: a if '' else b
bytes_pick = lambda a, b: a if b'' else b


def captured(seed):
    return lambda flag, a: combine(a, seed) if flag else seed

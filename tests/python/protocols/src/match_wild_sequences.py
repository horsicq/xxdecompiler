# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def pair(value):
    match value:
        case [_, _]: return 1
        case _: return 0

def star(value):
    match value:
        case [*tail]: return tail
        case _: return None

def wildcard_star(value):
    match value:
        case [*_, _, _]: return 1
        case _: return 0

def any_sequence(value):
    match value:
        case [*_]: return 1
        case _: return 0

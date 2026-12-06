# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT

def simple(target):
    try:
        target.body(17)
    finally:
        target.finish(23)

def allocated_locals(target):
    try:
        middle = target.body(31)
    finally:
        ending = target.finish(47)
    return middle, ending

def combined(target):
    try:
        target.body(53)
    except Problem:
        target.handle(59)
    finally:
        target.finish(61)

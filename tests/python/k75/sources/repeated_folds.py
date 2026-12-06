# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(flag):
    if flag:
        return (None, -1)
    return (None, -1)


def choose_number(flag):
    if flag:
        return (5, -4)
    return (5, -4)


def definitions(flag):
    def first(value=None, count=-1):
        return value

    def second(value=None, count=-1):
        return count

    if flag:
        return first
    return second

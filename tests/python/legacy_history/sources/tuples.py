# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def literal():
    return (3, 5, 7)


def nested():
    return (11, (13, 17), 19)


def branch(flag, consume):
    if flag:
        consume((23, 29, 31))
    else:
        consume((37, 41))

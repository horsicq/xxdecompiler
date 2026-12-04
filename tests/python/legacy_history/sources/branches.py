# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def decision(a, b, c, d, left, right):
    if (a() or b()) and (c() or d()):
        left()
    else:
        right()


def ordered(a, b, c, consume):
    if a() or b() or c():
        consume(11)
    else:
        consume(23)


def identity(value, other):
    if value is other:
        return 17
    return 31

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
a,b = b,a
a,b,c = c,a,b

def swapped(a,b,c):
    a,b = b,a
    a,b,c = c,a,b
    for x in a:
        a,b = b,a
    return a,b,c

class C:
    x,y = left(),right()

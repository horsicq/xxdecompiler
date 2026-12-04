# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def values(xs, ys):
 return (x+y for x in xs if x for y in ys if y)

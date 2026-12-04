# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def choose(flag, a, b):
 value = (a() if flag else b())
 return value + 1

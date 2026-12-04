# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(a):
 return lambda b=1,*,c=2:a+b+c

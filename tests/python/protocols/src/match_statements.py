# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 y = 0
 match x:
  case 1: y = 1
  case [a,b]: y = a+b
  case _: y = 3
 return y

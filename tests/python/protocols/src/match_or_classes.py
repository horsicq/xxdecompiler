# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case C(a) | D(a):
   return a
  case _:
   return 0

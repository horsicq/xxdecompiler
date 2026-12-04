# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case 1:
   result = 2
  case [a, b]:
   result = a + b
  case _:
   result = 3
 return result * 2

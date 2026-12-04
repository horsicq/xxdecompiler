# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case [C(a), {"b": [b, *tail]}]:
   return a, b, tail
  case _:
   return None

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case ns.Record(a=one, b=[two, three]):
   return one, two, three
  case C():
   return 1
  case _:
   return 0

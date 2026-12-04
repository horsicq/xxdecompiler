# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 try:
  use(x)
 except* ValueError as e:
  match x:
   case 1:
    handle(e)
   case _:
    other(e)
 return x

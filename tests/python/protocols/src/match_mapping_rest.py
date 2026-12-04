# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case {"a": a, **rest} if a > 1:
   return rest
  case {**rest}:
   return rest
  case _:
   return None

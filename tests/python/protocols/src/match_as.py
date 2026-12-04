# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(x):
 match x:
  case [1, value] as whole: return whole
  case {"a": value} as whole: return value
  case _: return None

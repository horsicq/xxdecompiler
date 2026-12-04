# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(xs):
 for x in xs:
  try:
   if x:
    continue
   break
  except E:
   continue
  finally:
   x(1)

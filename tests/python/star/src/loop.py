# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(xs):
 for x in xs:
  try:
   use(x)
  except* ValueError as e:
   handle(e)
 return xs

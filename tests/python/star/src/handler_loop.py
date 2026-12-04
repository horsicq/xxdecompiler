# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(xs):
 try:
  use(xs)
 except* ValueError as e:
  for x in xs:
   handle(e,x)
 return xs

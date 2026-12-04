# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(code,g,l):
 global result
 try:
  exec code in g,l
 except E:
  pass
 return result

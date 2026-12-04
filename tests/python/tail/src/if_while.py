# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(permitted,current):
 if permitted:
  while current:
   current = advance(current)
 return current

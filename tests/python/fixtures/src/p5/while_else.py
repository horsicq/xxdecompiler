# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def scan(n):
 while n > 0:
  n -= 1
  if stop(n):
   break
 else:
  empty()
 return n

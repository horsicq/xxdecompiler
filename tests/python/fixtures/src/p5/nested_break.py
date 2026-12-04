# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def scan(left, right):
 for a in left:
  for b in right:
   if a == b:
    break
   visit(a,b)
  after(a)

# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def scan(left, right):
 for a in left:
  if a:
   continue
  for b in right:
   if b:
    continue
   visit(a,b)

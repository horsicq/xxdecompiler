# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def scan(items, next_item):
 for a in items:
  while True:
   b = next_item()
   if b == a:
    break
   if b:
    continue
   visit(b)
 return a

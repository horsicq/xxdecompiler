# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def scan(items):
 for item in items:
  if item:
   break
  visit(item)
 else:
  empty()
 done()

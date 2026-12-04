# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def scan(items, choose):
 total = 0
 for item in items:
  total += item if choose(item) else 2
 return total

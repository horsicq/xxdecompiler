# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def scan(next_item):
 while True:
  item = next_item()
  if item:
   break
 return item

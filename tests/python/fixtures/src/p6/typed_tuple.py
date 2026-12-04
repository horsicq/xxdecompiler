# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def parse(value):
 try:
  result = convert(value)
 except (ValueError, TypeError):
  result = 0
 return result

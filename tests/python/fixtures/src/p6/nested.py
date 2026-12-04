# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def parse(value):
 try:
  try:
   result = convert(value)
  except TypeError:
   result = 0
 except ValueError:
  result = 1
 return result

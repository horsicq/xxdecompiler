# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def parse(value):
 try:
  result = convert(value)
 except ValueError:
  result = fallback(value)
 else:
  result = finish(result)
 return result

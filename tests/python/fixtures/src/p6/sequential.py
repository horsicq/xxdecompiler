# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def stages(value):
 try:
  left = read(value)
 except LookupError:
  return value
 try:
  write(left)
 except TypeError:
  return left
 raise RuntimeError(value)

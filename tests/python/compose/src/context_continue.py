# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(values, manager):
 for value in values:
  try:
   with manager:
    if skip(value):
     continue
    use(value)
  except ValueError:
   pass
 return values

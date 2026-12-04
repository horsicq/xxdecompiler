# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(values):
 for value in values:
  try:
   record(value)
   continue
  except ValueError:
   pass
  recover(value)
 return values

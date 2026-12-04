# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(values):
 for value in values:
  try:
   use(value)
  except ValueError:
   if stop(value):
    break
   continue
 return values

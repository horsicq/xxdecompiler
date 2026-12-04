# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(manager, values):
 for value in values:
  with manager:
   if value:
    break
   use(value)
 return values

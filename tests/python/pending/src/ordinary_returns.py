# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(manager, value):
 if value:
  with manager:
   use(value)
  if finish(value):
   other(value)
 else:
  other(value)

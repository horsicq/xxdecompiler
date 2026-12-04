# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(value):
 if value:
  try:
   use(value)
  except ValueError as error:
   report(error)
 else:
  finish()
 return value

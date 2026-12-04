# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(value):
 try:
  use(value)
 except ValueError:
  if value:
   try:
    repair(value)
   except KeyError:
    pass
 return value

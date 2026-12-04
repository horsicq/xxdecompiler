# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(value):
 try:
  while value:
   if stop(value):
    break
   value = step(value)
 except ValueError:
  recover()
 return value

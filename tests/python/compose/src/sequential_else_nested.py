# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(value):
 try:
  mode = read(value)
 except ValueError:
  mode = 0
 else:
  prepare(value)
  try:
   commit(value)
  except KeyError:
   pass
 return mode

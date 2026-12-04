# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(value):
 try:
  try:
   return fast(value)
  except KeyError:
   token = slow(value)
 except ValueError:
  report(value)
 else:
  if token:
   commit(token)
 return value

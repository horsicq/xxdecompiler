# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(kind, token):
 if kind == 1:
  prepare()
 elif kind == 2:
  try:
   use(token)
  finally:
   cleanup()
 elif kind == 3:
  recover()
 else:
  raise ValueError(kind)
 return token

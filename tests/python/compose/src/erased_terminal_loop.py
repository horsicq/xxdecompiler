# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit(value):
 if invalid(value):
  raise ValueError(value)
 while True:
  try:
   return read(value)
  except KeyError:
   raise
  except ValueError as error:
   if accepted(error):
    return None
   raise

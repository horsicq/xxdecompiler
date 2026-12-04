# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only input. Never import or execute.

def visit():
 try:
  prepare()
 except ValueError:
  if enabled:
   recover()
  else:
   finish()
 after()
 return marker
